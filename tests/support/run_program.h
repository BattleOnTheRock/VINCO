// Starts another program and waits for its end, without a console window (header only, Windows only).
//   const vtest::ProgramEnd end = vtest::runProgram(program, {L"first", L"C:\\a folder\\"}, 30s);
//   check("it ends with 0", vtest::exitedWith(end, 0), vtest::told(end));
// When it returns, the program is gone and so is everything it has started: all of them live in one job, and nothing outlives that.
#pragma once
#include <windows.h>

#include <chrono>
#include <cwchar>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace vtest {

struct NotStarted { DWORD why = 0; };  // what Windows says
struct TookTooLong {};
struct Exited { DWORD code = 0; };
using ProgramEnd = std::variant<NotStarted, TookTooLong, Exited>;

inline bool exitedWith(const ProgramEnd& end, DWORD code) {
    const Exited* const e = std::get_if<Exited>(&end);
    return e && e->code == code;
}
inline std::string told(const ProgramEnd& end) {
    if (const NotStarted* const n = std::get_if<NotStarted>(&end)) return "it could not be started, Windows says " + std::to_string(n->why);
    if (const Exited* const e = std::get_if<Exited>(&end)) return "exit " + std::to_string(e->code);
    return "it did not end in time";
}

struct ForTheChild { std::wstring name, value; };  // one environment variable that only the child gets

namespace starting {

struct Close { void operator()(HANDLE h) const { CloseHandle(h); } };
using Handle = std::unique_ptr<std::remove_pointer_t<HANDLE>, Close>;

// One argument as the start code of the child takes it apart again: a backslash counts for itself, but not in front of a quote.
inline std::wstring oneArgument(std::wstring_view argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\r\n\v\"") == std::wstring_view::npos) return std::wstring(argument);
    std::wstring out = L"\"";
    std::size_t slashes = 0;
    for (const wchar_t c : argument) {
        if (c == L'"') out.append(slashes + 1, L'\\');
        slashes = c == L'\\' ? slashes + 1 : 0;
        out += c;
    }
    out.append(slashes, L'\\');  // the closing quote comes after them
    return out += L'"';
}

// The variables of this process with one more, which takes the place of one of the same name. Windows wants them sorted by name.
inline std::wstring environmentWith(const ForTheChild& more) {
    const auto compared = [&](std::wstring_view line) {  // the name in this line against the new one
        const std::wstring_view name = line.substr(0, line.find(L'=', 1));  // "=C:=C:\\x" has a name that begins with the sign
        return CompareStringOrdinal(name.data(), static_cast<int>(name.size()), more.name.data(), static_cast<int>(more.name.size()), TRUE);
    };
    std::wstring block;
    bool in = false;
    const auto add = [&](std::wstring_view line) { block.append(line), block += L'\0'; };
    if (wchar_t* const mine = GetEnvironmentStringsW()) {
        for (const wchar_t* at = mine; *at; at += std::wcslen(at) + 1) {
            const int order = compared(at);
            if (order == CSTR_EQUAL) continue;
            if (!in && order == CSTR_GREATER_THAN) add(more.name + L'=' + more.value), in = true;
            add(at);
        }
        FreeEnvironmentStringsW(mine);
    }
    if (!in) add(more.name + L'=' + more.value);
    return block += L'\0';
}

// Ends whatever still lives in the job, and waits until it is gone: only then are its files free.
inline void clear(HANDLE job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION closed{};
    closed.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
    closed.BasicLimitInformation.ActiveProcessLimit = 1;  // nobody comes in any more, so the list below has all of them
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &closed, sizeof closed);
    alignas(JOBOBJECT_BASIC_PROCESS_ID_LIST) BYTE room[sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST) + 256 * sizeof(ULONG_PTR)] = {};
    auto& list = *reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(room);
    std::vector<Handle> alive;
    if (QueryInformationJobObject(job, JobObjectBasicProcessIdList, &list, sizeof room, nullptr))
        for (DWORD i = 0; i < list.NumberOfProcessIdsInList; ++i)
            if (const HANDLE one = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(list.ProcessIdList[i]))) alive.emplace_back(one);
    TerminateJobObject(job, 1);
    for (const Handle& one : alive) WaitForSingleObject(one.get(), 10000);
}

}  // namespace starting

inline ProgramEnd runProgram(const std::filesystem::path& program, const std::vector<std::wstring>& arguments, std::chrono::milliseconds limit,
                             const std::optional<ForTheChild>& more = std::nullopt) {
    using namespace starting;
    std::wstring line = L"\"" + program.wstring() + L"\"";
    for (const std::wstring& a : arguments) (line += L' ') += oneArgument(a);
    std::wstring environment = more ? environmentWith(*more) : std::wstring();

    const Handle job(CreateJobObjectW(nullptr, nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION rule{};
    rule.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;  // also when this process dies while it waits
    if (!job || !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &rule, sizeof rule)) return NotStarted{GetLastError()};

    STARTUPINFOW how{};
    how.cb = sizeof how;
    PROCESS_INFORMATION made{};
    // It stands still until it is in the job, so that it cannot start anything outside of it.
    if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT,
                        more ? environment.data() : nullptr, nullptr, &how, &made))
        return NotStarted{GetLastError()};
    Handle process(made.hProcess), thread(made.hThread);
    if (!AssignProcessToJobObject(job.get(), process.get()) || ResumeThread(thread.get()) == static_cast<DWORD>(-1)) {
        const DWORD why = GetLastError();
        TerminateProcess(process.get(), 1);
        WaitForSingleObject(process.get(), 5000);
        return NotStarted{why};
    }
    thread.reset();

    ProgramEnd end = TookTooLong{};
    if (WaitForSingleObject(process.get(), static_cast<DWORD>(limit.count())) == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(process.get(), &code);
        end = Exited{code};
    }
    clear(job.get());
    return end;
}

inline std::filesystem::path thisProgram() {  // for a test that starts itself in another part
    std::wstring name(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
        if (n < name.size()) return name.substr(0, n);
        name.resize(name.size() * 2);
    }
}

}  // namespace vtest
