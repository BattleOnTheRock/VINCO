// Signal recorder: a bounded in-memory event log with a writer thread. Native-free and
// overlay-free, so signaltest checks it offline.
//
// - Master switch OFF (default): Record() drops everything, no thread runs, no file is touched.
// - Sources are switched one by one (bit mask); an event of a switched-off source is dropped.
// - History: the newest events for the live view, at most `historyBytes` (default 4 MB).
// - Pending: events not yet written, at most `pendingBytes`; when the disk cannot keep up the
//   oldest pending events are dropped and counted (never blocks the caller).
// - File: <dir>/ViceHook_Signals.log, written only by the worker thread. Before a write would
//   take it past `rotateBytes` (default 2 MB) it becomes ViceHook_Signals.1.log (one old file
//   is kept) and a new file is started.
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

namespace vhsignals {

enum Source : uint32_t {
    kNatives = 1u << 0,    // native tracer lines (ViceHook core) and native counts
    kDiscovery = 1u << 1,  // one summary per discovery scan pass
    kEntities = 1u << 2,   // entities appearing/leaving between passes, new model keys, spawns
    kMenu = 1u << 3,       // menu open/close, page changes, activated options
    kFaults = 1u << 4,     // native faults (SEH) and rejected scan results
    kRecorder = 1u << 5,   // the recorder's own notes (start, rotation); always on while enabled
};
constexpr uint32_t kAllSources = kNatives | kDiscovery | kEntities | kMenu | kFaults;

inline const char* sourceTag(uint32_t source) {
    switch (source) {
        case kNatives: return "NATIVE";
        case kDiscovery: return "SCAN";
        case kEntities: return "ENTITY";
        case kMenu: return "MENU";
        case kFaults: return "FAULT";
        case kRecorder: return "REC";
        default: return "?";
    }
}

struct Event {
    uint64_t seq = 0;
    uint32_t source = 0;
    std::string stamp;  // local time hh:mm:ss.mmm
    std::string text;
};

struct Stats {
    uint64_t recorded = 0;        // accepted events
    uint64_t filtered = 0;        // dropped: master OFF or source switched off
    uint64_t droppedPending = 0;  // dropped before they were written (disk too slow / failing)
    uint64_t written = 0;         // events written to the file
    uint64_t bytesWritten = 0;
    uint64_t rotations = 0;
    uint64_t writeErrors = 0;
    size_t historyEvents = 0, historyBytes = 0, pendingEvents = 0, pendingBytes = 0;
};

struct Options {
    size_t historyBytes = 4u << 20;
    size_t pendingBytes = 4u << 20;
    uint64_t rotateBytes = 2u << 20;
    // File names in the directory; the menu passes this run's names (ViceLogs, date and time).
    std::string fileName = "ViceHook_Signals.log", oldFileName = "ViceHook_Signals.1.log";
    size_t maxTextBytes = 480;  // one event's text, after sanitising
    std::function<std::string()> clock;  // local time stamp; default hh:mm:ss.mmm
};

// Printable single-line text: control characters become spaces, at most maxBytes (cut on a
// UTF-8 boundary, "..." appended).
inline std::string sanitize(std::string_view text, size_t maxBytes) {
    std::string out;
    out.reserve(std::min(text.size(), maxBytes));
    for (char c : text) out.push_back(static_cast<unsigned char>(c) < 0x20 || c == 0x7F ? ' ' : c);
    if (out.size() > maxBytes) {
        size_t cut = maxBytes >= 3 ? maxBytes - 3 : 0;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
        out.resize(cut);
        out += "...";
    }
    return out;
}

inline std::string localStamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char b[16];
    snprintf(b, sizeof(b), "%02d:%02d:%02d.%03d", tm.tm_hour, tm.tm_min, tm.tm_sec, static_cast<int>(ms));
    return b;
}

inline std::string formatLine(const Event& e) {
    char head[48];
    snprintf(head, sizeof(head), "[%s] %-6s ", e.stamp.c_str(), sourceTag(e.source));
    return head + e.text + "\n";
}

class Recorder {
public:
    static constexpr const char* kFileName = "ViceHook_Signals.log";
    static constexpr const char* kOldFileName = "ViceHook_Signals.1.log";

    explicit Recorder(Options options = {}) : options_(std::move(options)) {
        if (!options_.clock) options_.clock = localStamp;
    }
    ~Recorder() { Stop(); }
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    // Directory for the log file. The worker starts with the first SetEnabled(true).
    void SetDirectory(const std::filesystem::path& directory) {
        std::lock_guard<std::mutex> lock(mutex_);
        directory_ = directory;
    }

    void SetEnabled(bool on) {
        if (on && !worker_.joinable()) {
            stopping_ = false;
            worker_ = std::thread([this] { Run(); });
        }
        const bool was = enabled_.exchange(on);
        if (on && !was) Push(kRecorder, "recording ON (sources: " + SourceList(sources_.load()) + ")");
        if (!on && was) {
            Push(kRecorder, "recording OFF");
            Flush();
        }
    }
    bool Enabled() const { return enabled_.load(); }

    void SetSources(uint32_t mask) { sources_ = mask & kAllSources; }
    uint32_t Sources() const { return sources_.load(); }
    bool Wants(uint32_t source) const { return enabled_.load() && (sources_.load() & source) != 0; }

    // Thread-safe; never blocks on file I/O. Returns false when the event was filtered.
    bool Record(uint32_t source, std::string_view text) {
        if (!Wants(source)) {
            std::lock_guard<std::mutex> lock(mutex_);
            ++stats_.filtered;
            return false;
        }
        Push(source, std::string(text));
        return true;
    }

    // Newest last.
    std::vector<Event> Recent(size_t count) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const size_t n = std::min(count, history_.size());
        return std::vector<Event>(history_.end() - static_cast<std::ptrdiff_t>(n), history_.end());
    }
    void ClearHistory() {
        std::lock_guard<std::mutex> lock(mutex_);
        history_.clear();
        historyBytes_ = 0;
    }
    Stats GetStats() const {
        std::lock_guard<std::mutex> lock(mutex_);
        Stats s = stats_;
        s.historyEvents = history_.size();
        s.historyBytes = historyBytes_;
        s.pendingEvents = pending_.size();
        s.pendingBytes = pendingBytes_;
        return s;
    }

    // Wakes the worker; with wait, returns once everything pending was handled (or failed).
    void Flush(bool wait = false) {
        std::unique_lock<std::mutex> lock(mutex_);
        flushRequested_ = true;
        wake_.notify_all();
        if (wait && worker_.joinable())
            idle_.wait_for(lock, std::chrono::seconds(5), [this] { return pending_.empty() && !flushRequested_; });
    }

    // Writes what is pending and ends the worker (plugin shutdown). Recording stays possible
    // afterwards only after SetEnabled(true) again.
    void Stop() {
        if (!worker_.joinable()) return;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
            wake_.notify_all();
        }
        worker_.join();
        enabled_ = false;
    }

    std::filesystem::path FilePath() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return directory_.empty() ? std::filesystem::path() : directory_ / options_.fileName;
    }

    static std::string SourceList(uint32_t mask) {
        std::string out;
        for (uint32_t s : {kNatives, kDiscovery, kEntities, kMenu, kFaults})
            if (mask & s) out += (out.empty() ? "" : ", ") + std::string(sourceTag(s));
        return out.empty() ? "none" : out;
    }

private:
    void Push(uint32_t source, std::string text) {
        Event e;
        e.source = source;
        e.stamp = options_.clock();
        e.text = sanitize(text, options_.maxTextBytes);
        const size_t bytes = e.text.size() + e.stamp.size() + 16;
        std::lock_guard<std::mutex> lock(mutex_);
        e.seq = ++seq_;
        ++stats_.recorded;
        history_.push_back(e);
        historyBytes_ += bytes;
        while (historyBytes_ > options_.historyBytes && history_.size() > 1) {
            historyBytes_ -= history_.front().text.size() + history_.front().stamp.size() + 16;
            history_.pop_front();
        }
        pending_.push_back(std::move(e));
        pendingBytes_ += bytes;
        while (pendingBytes_ > options_.pendingBytes && pending_.size() > 1) {
            pendingBytes_ -= pending_.front().text.size() + pending_.front().stamp.size() + 16;
            pending_.pop_front();
            ++stats_.droppedPending;
        }
        wake_.notify_all();
    }

    void Run() {
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            wake_.wait_for(lock, std::chrono::milliseconds(500),
                           [this] { return stopping_ || flushRequested_ || pending_.size() >= 64; });
            std::deque<Event> batch;
            batch.swap(pending_);
            pendingBytes_ = 0;
            const std::filesystem::path dir = directory_;
            const bool stop = stopping_;
            lock.unlock();
            size_t done = 0;
            const bool ok = WriteBatch(dir, batch, done);
            lock.lock();
            if (!ok) {
                ++stats_.writeErrors;
                // Put the unwritten rest back in front (bounded again by Push's limit on the next event).
                for (size_t i = batch.size(); i > done; --i) {
                    pendingBytes_ += batch[i - 1].text.size() + batch[i - 1].stamp.size() + 16;
                    pending_.push_front(std::move(batch[i - 1]));
                }
                while (pendingBytes_ > options_.pendingBytes && pending_.size() > 1) {
                    pendingBytes_ -= pending_.front().text.size() + pending_.front().stamp.size() + 16;
                    pending_.pop_front();
                    ++stats_.droppedPending;
                }
            }
            flushRequested_ = false;
            idle_.notify_all();
            if (stop) return;
            if (!ok) {
                // Back off after a failure instead of spinning on a full disk.
                wake_.wait_for(lock, std::chrono::seconds(2), [this] { return stopping_; });
            }
        }
    }

    // Worker thread only (no lock held). `done` = events written from the front of the batch.
    bool WriteBatch(const std::filesystem::path& dir, const std::deque<Event>& batch, size_t& done) {
        done = 0;
        if (batch.empty()) return true;
        if (dir.empty()) return false;
        std::error_code ec;
        const auto path = dir / options_.fileName;
        uint64_t size = std::filesystem::exists(path, ec) ? std::filesystem::file_size(path, ec) : 0;
        if (ec) size = 0;
        std::ofstream out(path, std::ios::binary | std::ios::app);
        if (!out) return false;
        for (const Event& e : batch) {
            const std::string line = formatLine(e);
            if (size > 0 && size + line.size() > options_.rotateBytes) {
                out.close();
                if (!Rotate(dir, options_)) return false;
                CountRotation();
                size = 0;
                out.open(path, std::ios::binary | std::ios::app);
                if (!out) return false;
            }
            out.write(line.data(), static_cast<std::streamsize>(line.size()));
            if (!out) return false;
            size += line.size();
            ++done;
            AddWrittenUnlocked(line.size());
        }
        out.flush();
        return static_cast<bool>(out);
    }

    static bool Rotate(const std::filesystem::path& dir, const Options& o) {
        std::error_code ec;
        std::filesystem::remove(dir / o.oldFileName, ec);
        std::filesystem::rename(dir / o.fileName, dir / o.oldFileName, ec);
        return !ec;
    }
    void CountRotation() {
        std::lock_guard<std::mutex> lock(mutex_);
        ++stats_.rotations;
    }
    void AddWrittenUnlocked(size_t bytes) {
        std::lock_guard<std::mutex> lock(mutex_);
        ++stats_.written;
        stats_.bytesWritten += bytes;
    }

    Options options_;
    mutable std::mutex mutex_;
    std::condition_variable wake_, idle_;
    std::thread worker_;
    std::atomic<bool> enabled_{false};
    std::atomic<uint32_t> sources_{kAllSources & ~kNatives};  // the tracer hooks natives: opt in
    bool stopping_ = false, flushRequested_ = false;
    std::filesystem::path directory_;
    std::deque<Event> history_, pending_;
    size_t historyBytes_ = 0, pendingBytes_ = 0;
    uint64_t seq_ = 0;
    Stats stats_;
};

}  // namespace vhsignals
