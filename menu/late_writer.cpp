#include "late_writer.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <map>
#include <set>
#include <vector>

#include "file_core.h"

namespace vhwriter {
namespace {

using filecore::Time;
using Path = std::filesystem::path;

struct Job {
    Path path;
    std::wstring name;    // one spelling for each file
    std::string text;
    Time before{};        // of the file when the text was handed over
    int fails = 0;
    ULONGLONG next = 0;   // not before
    ULONGLONG last = 0;   // at the end: not after. 0: it has not failed there yet
};

std::wstring nameOf(const Path& path) {
    std::wstring name = path.lexically_normal().make_preferred().wstring();
    std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return name;
}
Time timeOf(const Path& path) {
    std::error_code ec;
    const Time time = std::filesystem::last_write_time(path, ec);
    return ec ? Time{} : time;
}
// Is it plain that nothing can be written there? As patient as writeNow: three looks, 10 ms apart.
bool takes(const Path& path) {
    for (int look = 0;; ++look, Sleep(10)) {
        const HANDLE old = CreateFileW(path.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const DWORD why = GetLastError();
        if (old != INVALID_HANDLE_VALUE) return CloseHandle(old), (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY) == 0;
        if (why == ERROR_FILE_NOT_FOUND) return true;  // a new file. Without its folder it would be another number
        if (why == ERROR_PATH_NOT_FOUND || look == 2) return false;
    }
}

struct Lock {
    SRWLOCK& it;
    explicit Lock(SRWLOCK& lock) : it(lock) { AcquireSRWLockExclusive(&it); }
    ~Lock() { ReleaseSRWLockExclusive(&it); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
};

class Writer final : public filecore::Behind {
public:
    bool start(const Voice& voice) {
        {
            const Lock hold(lock_);
            if (thread_ || runs_) return false;
            voice_ = voice, ends_ = false, over_ = false;
        }
        HMODULE self = nullptr;  // the thread holds the module: if stop() does not wait for its end, its code is still there
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&thread), &self)) return false;
        filecore::g_behind = this;
        thread_ = CreateThread(nullptr, 0, thread, self, 0, nullptr);
        if (!thread_) filecore::g_behind = nullptr, FreeLibrary(self);
        return thread_ != nullptr;
    }
    bool stop(unsigned most) {
        if (!thread_) return true;
        const bool over = finish(most);
        if (over) WaitForSingleObject(thread_, 2000);  // only its last steps: afterwards the module is as free as before
        CloseHandle(thread_), thread_ = nullptr;
        filecore::g_behind = nullptr;
        return over;
    }

    bool finish(unsigned most) override {
        const Lock hold(lock_);
        ends_ = true;
        WakeAllConditionVariable(&work_);
        const ULONGLONG from = GetTickCount64();
        for (ULONGLONG gone = 0; runs_ && !over_ && gone < most; gone = GetTickCount64() - from) SleepConditionVariableSRW(&rest_, &lock_, static_cast<DWORD>(most - gone), 0);
        return over_ || !runs_;  // one that has not begun yet finds nothing to do
    }

    bool write(const Path& path, const std::string& text) override {
        if (path.empty() || !takes(path) || !folderTakes(path)) return false;
        Job job{path, nameOf(path), text, timeOf(path)};
        {
            const Lock hold(lock_);
            if (runs_ && !ends_) {
                if (const auto old = find(job.name); old != waiting_.end()) *old = std::move(job);
                else waiting_.push_back(std::move(job));
                WakeAllConditionVariable(&work_);
                return true;
            }
        }
        return filecore::writeWhole(path, text);
    }
    bool waits(const Path& path, std::string& text) override {
        const std::wstring name = nameOf(path);
        const Lock hold(lock_);
        const Job* const job = newest(name);
        if (job) text = job->text;
        return job != nullptr;
    }
    bool ours(const Path& path, Time time) override {
        const std::wstring name = nameOf(path);
        const Lock hold(lock_);
        const auto last = written_.find(name);
        return newest(name) || (last != written_.end() && last->second == time);
    }
    void settle(const Path& path) override {
        const std::wstring name = path.empty() ? std::wstring() : nameOf(path);
        const Lock hold(lock_);
        const auto open = [&](const Job& job) { return job.fails == 0 && (name.empty() || job.name == name); };
        while (!over_ && ((doing_ && open(*doing_)) || std::any_of(waiting_.begin(), waiting_.end(), open))) SleepConditionVariableSRW(&rest_, &lock_, INFINITE, 0);
    }
    void drop(const Path& path) override {
        const std::wstring name = nameOf(path);
        const Lock hold(lock_);
        for (;;) {
            if (const auto old = find(name); old != waiting_.end()) waiting_.erase(old), WakeAllConditionVariable(&rest_);
            if (!doing_ || doing_->name != name) return;
            SleepConditionVariableSRW(&rest_, &lock_, INFINITE, 0);
        }
    }

private:
    static DWORD WINAPI thread(void* self);
    // May a file be made in that folder at all? Below "Program Files" often not. Asked until the answer is yes, for each folder.
    bool folderTakes(const Path& path) {
        const std::wstring folder = nameOf(path.parent_path());
        {
            const Lock hold(lock_);
            if (folders_.count(folder)) return true;
        }
        const HANDLE part = CreateFileW(Path(path).concat(L".part").c_str(), GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_NEW,
                                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (part == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) return false;
        if (part != INVALID_HANDLE_VALUE) CloseHandle(part);
        const Lock hold(lock_);
        return folders_.insert(folder), true;
    }
    std::vector<Job>::iterator find(const std::wstring& name) {
        return std::find_if(waiting_.begin(), waiting_.end(), [&](const Job& job) { return job.name == name; });
    }
    const Job* newest(const std::wstring& name) {
        if (const auto job = find(name); job != waiting_.end()) return &*job;
        return doing_ && doing_->name == name ? doing_ : nullptr;
    }
    // The next text whose time has come. False: it is to end, and nothing is left.
    bool next(Job& job) {
        const Lock hold(lock_);
        for (runs_ = true;;) {
            const ULONGLONG now = GetTickCount64();
            const auto it = std::find_if(waiting_.begin(), waiting_.end(), [&](const Job& one) { return (ends_ && !one.last) || one.next <= now; });
            if (it != waiting_.end()) {
                job = std::move(*it), waiting_.erase(it), doing_ = &job;
                return true;
            }
            if (ends_ && waiting_.empty()) return false;
            ULONGLONG until = now + 60'000;
            for (const Job& one : waiting_) until = std::min(until, one.next);
            SleepConditionVariableSRW(&work_, &lock_, static_cast<DWORD>(until - now), 0);
        }
    }
    void doOne(Job& job) {
        const std::string file = job.path.filename().u8string();
        const std::wstring name = job.name;
        const Time now = timeOf(job.path);
        bool theirs, good = false;
        {
            const Lock hold(lock_);
            const auto last = written_.find(job.name);
            theirs = job.before != Time{} && now != Time{} && now != job.before && (last == written_.end() || last->second != now);
        }
        Time time{};
        if (!theirs) good = filecore::writeNow(job.path, job.text, &time);
        const int fails = job.fails + !good;
        bool again = false, atTheEnd;
        {
            const Lock hold(lock_);
            doing_ = nullptr, atTheEnd = ends_;
            const bool newer = find(job.name) != waiting_.end();  // then this text no longer counts
            if (good) written_[job.name] = time;
            else if (const ULONGLONG at = GetTickCount64(); !theirs && !newer && (!ends_ || !job.last || at < job.last)) {
                if (ends_ && !job.last) job.last = at + kEndPatience;  // from its first try there: so there is a second one, however slow the disk is
                job.fails = fails, job.next = at + (ends_ ? kEndPause : (std::min)(250ull << (std::min)(fails - 1, 7), 30'000ull));
                waiting_.push_back(std::move(job)), again = true;
            }
            else if (newer) return WakeAllConditionVariable(&rest_);
            WakeAllConditionVariable(&rest_);
        }
        if (theirs) return say("VINCO: " + file + ": another program has written it meanwhile, so it stays as it is");
        if (good) return told_.erase(name) ? say("VINCO: " + file + " could be written now") : void();
        if (again && (atTheEnd || fails != kTold || !told_.insert(name).second)) return;
        say("VINCO: " + file + (again ? " cannot be written: another program has it open, or the disk is full. It is tried again" : " could not be written, the old one stays"));
        if (again && voice_.tell) voice_.tell(file + " cannot be saved just now. VINC\xC3\x98 tries again until it works");
    }
    void say(const std::string& line) const {
        if (voice_.log) voice_.log(line);
    }

    static constexpr ULONGLONG kEndPatience = 500, kEndPause = 50;  // ms at the end for a file that another program holds: a virus scanner lets go soon
    static constexpr int kTold = 5;  // so many tries are nearly four seconds
    SRWLOCK lock_ = SRWLOCK_INIT;
    CONDITION_VARIABLE work_ = CONDITION_VARIABLE_INIT, rest_ = CONDITION_VARIABLE_INIT;  // there is something to do; something has been done
    std::vector<Job> waiting_;       // in the order in which they came, one for each file
    const Job* doing_ = nullptr;     // the thread's own, which it leaves as it is meanwhile
    std::map<std::wstring, Time> written_;
    std::set<std::wstring> folders_;  // in which files can be made
    std::set<std::wstring> told_;     // only the thread's: the player knows that they cannot be written
    bool runs_ = false, ends_ = false, over_ = false;
    HANDLE thread_ = nullptr;
    Voice voice_;
};
Writer g_writer;

DWORD WINAPI Writer::thread(void* self) {
    Writer& w = g_writer;
    for (Job job; w.next(job);) {
        try {
            w.doOne(job);
        } catch (...) {  // no memory for a line of the log or for the list: that text is lost, the menu goes on
            const Lock hold(w.lock_);
            w.doing_ = nullptr;
            WakeAllConditionVariable(&w.rest_);
        }
    }
    {
        const Lock hold(w.lock_);
        w.runs_ = false, w.over_ = true;
        WakeAllConditionVariable(&w.rest_);
    }
    FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
}

}  // namespace

bool start(const Voice& voice) { return g_writer.start(voice); }
bool stop(unsigned most) { return g_writer.stop(most); }

}  // namespace vhwriter
