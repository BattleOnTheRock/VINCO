#include "story_memory.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace vinco::story {
namespace {

constexpr uint64_t kPiece = 0x10000, kPerTick = 0x100000;
constexpr int kRegionsPerTick = 8, kMostRegions = 512;  // each question to Windows may cost a millisecond under the layer
constexpr int kMapsPerTick = 4096;
constexpr uint64_t kWaits[] = {2000, 4000, 8000, 16000, 30000};
constexpr int kMostFaults = 3;

template <class... A>
std::string put(const char* format, A... args) {
    char text[200];
    snprintf(text, sizeof text, format, args...);
    return text;
}

}  // namespace

bool Finder::readBlock(Block& out) const {
    const uint64_t at = image::place(kBlockAt), size = image::place(kBlockSizeAt);
    return at && size && image::read(at, out.at) && image::read(size, out.size) && image::plausible(out.at) && (out.at & 7) == 0 && out.size >= kLeastBlock &&
           out.size <= kMostBlock && image::plausible(out.at + out.size - 1);
}
bool Finder::inside(uint64_t at, uint64_t bytes) const { return at >= block_.at && bytes <= block_.size && at - block_.at <= block_.size - bytes; }

// Every page of the block is there and may be read and written. Asked once for each block, a few regions a tick.
bool Finder::checkPages() {
    if (pages_ != Pages::unknown) return pages_ == Pages::good;
    if (pageAt_ < block_.at) pageAt_ = block_.at;
    const uint64_t end = block_.at + block_.size;
    for (int i = 0; i < kRegionsPerTick && pageAt_ < end; ++i, ++regions_) {
        MEMORY_BASIC_INFORMATION m{};
        constexpr DWORD kWritable = PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
        const bool good = regions_ < kMostRegions && VirtualQuery(reinterpret_cast<const void*>(pageAt_), &m, sizeof m) && m.State == MEM_COMMIT &&
                          (m.Type == MEM_PRIVATE || m.Type == MEM_MAPPED) && (m.Protect & kWritable) && !(m.Protect & (PAGE_GUARD | PAGE_NOACCESS));
        if (!good) {
            pages_ = Pages::bad;
            tell(put("the block of %llu KB cannot be used: page at +0x%llX, state 0x%lX, access 0x%lX", static_cast<unsigned long long>(block_.size / 1024),
                     static_cast<unsigned long long>(pageAt_ - block_.at), m.State, m.Protect));
            return false;
        }
        pageAt_ = reinterpret_cast<uint64_t>(m.BaseAddress) + m.RegionSize;
    }
    if (pageAt_ < end) return false;
    pages_ = Pages::good;
    return true;
}

uint64_t Finder::walk(int person, const Entry& entry) const {
    const Person& p = kPerson[person];
    if (static_cast<uint32_t>(entry.key) != p.character || !image::plausible(entry.owner)) return 0;
    uint8_t owner[kOwnerSize];
    const std::size_t need = std::max(what_.pointerAt + sizeof(uint64_t), kOwnerScope + sizeof(uint32_t));
    if (need > sizeof owner || what_.size > kMostRecord || !image::copyOut(entry.owner, owner, need)) return 0;
    uint32_t character = 0, scope = 0;
    int32_t number = 0;
    uint64_t thing = 0;
    std::memcpy(&character, owner + kOwnerCharacter, 4), std::memcpy(&number, owner + kOwnerNumber, 4);
    std::memcpy(&scope, owner + kOwnerScope, 4), std::memcpy(&thing, owner + what_.pointerAt, 8);
    if (character != p.character || number != p.number || scope != p.scope || !image::plausible(thing)) return 0;
    const uint64_t record = thing + what_.recordAt;
    if ((record & 3) || !inside(record, what_.size)) return 0;  // only the block was checked: nothing outside of it is ever written
    alignas(8) uint8_t copy[kMostRecord];
    return image::copyOut(record, copy, what_.size) && what_.fits(person, copy) ? record : 0;
}

void Finder::lookAtMap(uint64_t at) {
    Map map{};
    if (!inside(at, sizeof map) || !image::read(at, map)) return;
    if (map.type != image::place(kMapType) || map.entrySize != sizeof(Entry) || !map.count || map.count > map.room || map.room > kMostRoom) return;
    Entry entries[kMostRoom];
    const std::size_t bytes = map.room * sizeof(Entry);
    if (!inside(at + sizeof map, bytes) || !image::copyOut(at + sizeof map, entries, bytes)) return;
    for (uint32_t i = 0; i < map.room; ++i)
        for (int person = 0; person < kPersons; ++person) {
            const uint64_t record = walk(person, entries[i]);
            if (!record) continue;
            Place& seen = pass_[person];
            if (!seen.record) seen = {at, record, i, false};
            else if (seen.record != record) seen.twice = true;
        }
}

uint64_t Finder::record(int person) {
    if (person < 0 || person >= kPersons) return 0;
    Place& p = place_[person];
    if (!p.map) return 0;
    Block now;
    Map map{};
    Entry entry{};
    const bool same = readBlock(now) && now == block_ && pages_ == Pages::good && inside(p.map, sizeof map) && image::read(p.map, map) && map.type == image::place(kMapType) &&
                      map.entrySize == sizeof(Entry) && map.count && map.count <= map.room && map.room <= kMostRoom && p.index < map.room &&
                      inside(p.map + sizeof map, map.room * sizeof(Entry)) && image::read(p.map + sizeof map + p.index * sizeof entry, entry);
    const uint64_t record = same ? walk(person, entry) : 0;
    if (!record) p = {}, tell(put("person %d is no longer where it was", person));
    return record;
}

void Finder::startPass() {
    std::fill(std::begin(pass_), std::end(pass_), Place{});
    passing_ = true, sure_ = false, next_ = 0;
}

// 1 MB of the block, word by word. True when all of it has been seen.
bool Finder::search() {
    static std::vector<uint64_t> words(kPiece / sizeof(uint64_t));
    const uint64_t type = image::place(kMapType);
    int maps = 0;
    for (uint64_t done = 0; done < kPerTick && next_ < block_.size && maps < kMapsPerTick;) {
        const uint64_t bytes = std::min(kPiece, block_.size - next_) & ~uint64_t{7};
        if (!bytes) { next_ = block_.size; break; }
        if (!image::copyOut(block_.at + next_, words.data(), static_cast<std::size_t>(bytes))) {
            passing_ = false, ++faults_;
            tell(put("the block could not be read at +0x%llX (%d of %d)", static_cast<unsigned long long>(next_), faults_, kMostFaults));
            return true;
        }
        uint64_t seen = bytes;
        for (std::size_t i = 0; i < bytes / 8; ++i) {
            if (words[i] != type) continue;
            lookAtMap(block_.at + next_ + i * 8);
            if (++maps < kMapsPerTick) continue;
            seen = (i + 1) * 8;  // a block full of them: go on from here with the next tick
            break;
        }
        next_ += seen, done += seen;
    }
    return next_ >= block_.size;
}

Finder::State Finder::tick(uint64_t now, unsigned people) {
    if (!image::known()) return State::notHere;
    if (faults_ >= kMostFaults) return State::resting;  // until the next load
    const auto fail = [&] {
        again_ = now + kWaits[std::min(tries_, static_cast<int>(std::size(kWaits)) - 1)];
        ++tries_, passEnd_ = now;
        return State::resting;
    };
    Block block;
    if (!readBlock(block)) {
        if (block_.at) forget();
        return now < again_ ? State::resting : fail();
    }
    if (!(block == block_)) {
        if (block_.at) forget();
        block_ = block;
    }
    if (pages_ == Pages::bad) return State::resting;
    if (!checkPages()) return pages_ == Pages::bad ? State::resting : State::searching;

    const auto everybody = [&] {
        for (int i = 0; i < kPersons; ++i)
            if ((people >> i & 1) && !place_[i].map) return false;
        return true;
    };
    if (!passing_) {
        if (sure_ && everybody()) return State::ready;
        if (now < again_) return State::resting;
        startPass();
        // Where it was last time: enough to read, the pass still has to confirm it. Only the first pass after a load or in a new block: later
        // ones know more than the hint does, also that somebody is there twice and must not be used.
        if (!hinted_ && hint_) {
            lookAtMap(block_.at + hint_);
            for (int i = 0; i < kPersons; ++i)
                if (!place_[i].map && pass_[i].record && !pass_[i].twice) place_[i] = pass_[i];
            std::fill(std::begin(pass_), std::end(pass_), Place{});
        }
        hinted_ = true;
    }
    if (!search()) return everybody() ? State::ready : State::searching;
    if (!passing_) return fail();  // it could not be read
    passing_ = false, sure_ = true, faults_ = 0, passEnd_ = now;
    for (int i = 0; i < kPersons; ++i) {
        place_[i] = pass_[i].twice ? Place{} : pass_[i];
        if (pass_[i].twice) tell(put("person %d is there twice: neither is used", i));
        if (!place_[i].map) continue;
        hint_ = place_[i].map - block_.at;
        tell(put("person %d found: map +0x%llX, entry %u, record +0x%llX, block %llu KB", i, static_cast<unsigned long long>(hint_), place_[i].index,
                 static_cast<unsigned long long>(place_[i].record - block_.at), static_cast<unsigned long long>(block_.size / 1024)));
    }
    if (!everybody()) return fail();
    tries_ = 0, again_ = now + kWaits[0];  // should it get lost at once: not a search every tick
    return State::ready;
}

void Finder::hurry(uint64_t now) {
    tries_ = 0;
    again_ = std::min(again_, passEnd_ ? std::max(now, passEnd_ + kWaits[0]) : now);
}
void Finder::forget() {
    block_ = {}, pages_ = Pages::unknown, pageAt_ = 0, regions_ = 0;
    std::fill(std::begin(place_), std::end(place_), Place{});
    passing_ = sure_ = hinted_ = false;
    next_ = again_ = passEnd_ = 0, tries_ = faults_ = 0;
}
std::string Finder::news() {
    std::string out;
    out.swap(news_);
    return out;
}

}  // namespace vinco::story
