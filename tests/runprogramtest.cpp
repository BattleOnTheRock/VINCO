// The helper that starts other programs (support/run_program.h). This program starts itself in several small parts:
//   code <n>          ends with this exit code
//   stay              does not end
//   write <file> ...  writes the arguments behind the file into it, one in a line, and then the variable VT_ONLY_CHILD
//   family <file>     starts one that stays, writes that one's number into the file, and stays as well
//   leave <file>      the same, but ends
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "support/check.h"
#include "support/run_program.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

constexpr wchar_t kVariable[] = L"VT_ONLY_CHILD";
constexpr auto kPlenty = 60s;  // for one that ends by itself: hardly a tenth of a second, but the computer may be busy

std::wstring variable(const wchar_t* name) {
    wchar_t value[200] = L"(none)";
    GetEnvironmentVariableW(name, value, static_cast<DWORD>(std::size(value)));
    return value;
}
std::string bytes(const std::wstring& text) { return {reinterpret_cast<const char*>(text.data()), text.size() * sizeof(wchar_t)}; }
std::wstring textIn(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    const std::string all{std::istreambuf_iterator<char>(in), {}};
    return {reinterpret_cast<const wchar_t*>(all.data()), all.size() / sizeof(wchar_t)};
}
std::string narrow(const std::wstring& text) {
    std::string out;
    for (const wchar_t c : text) out += c < 0x7F ? static_cast<char>(c) : '?';
    return out;
}

int child(int count, wchar_t** argv) {
    const std::wstring part = argv[1];
    if (part == L"code") return _wtoi(argv[2]);
    if (part == L"write") {
        std::wstring all;
        for (int i = 3; i < count; ++i) (all += argv[i]) += L'\n';
        std::ofstream(argv[2], std::ios::binary) << bytes(all + variable(kVariable) + L'\n');
        return 0;
    }
    if (part == L"family" || part == L"leave") {
        std::wstring line = L"\"" + vtest::thisProgram().wstring() + L"\" stay";
        STARTUPINFOW how{};
        how.cb = sizeof how;
        PROCESS_INFORMATION made{};
        if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &made)) return 9;
        CloseHandle(made.hThread), CloseHandle(made.hProcess);
        std::ofstream(argv[2]) << made.dwProcessId << "\n";
        if (part == L"leave") return 5;
    }
    Sleep(INFINITE);
    return 0;
}

DWORD numberIn(const fs::path& file) {
    DWORD id = 0;
    std::ifstream(file) >> id;
    return id;
}
bool runs(DWORD id) {
    const HANDLE it = OpenProcess(SYNCHRONIZE, FALSE, id);
    if (!it) return false;
    const bool alive = WaitForSingleObject(it, 0) == WAIT_TIMEOUT;
    CloseHandle(it);
    return alive;
}
DWORD handles() {
    DWORD count = 0;
    GetProcessHandleCount(GetCurrentProcess(), &count);
    return count;
}

void ends(const fs::path& self) {
    using vtest::runProgram, vtest::told;
    vtest::ProgramEnd end = runProgram(self, {L"code", L"0"}, kPlenty);
    check("one that ends well", vtest::exitedWith(end, 0) && !vtest::exitedWith(end, 1), told(end));
    end = runProgram(self, {L"code", L"41"}, kPlenty);
    check("one that ends with another code", vtest::exitedWith(end, 41) && told(end) == "exit 41", told(end));
    end = runProgram(self, {L"code", L"258"}, kPlenty);
    check("a code that Windows uses for a wait is only a code", vtest::exitedWith(end, WAIT_TIMEOUT), told(end));

    const auto from = std::chrono::steady_clock::now();
    end = runProgram(self, {L"stay"}, 300ms);
    const auto took = std::chrono::steady_clock::now() - from;
    check("one that does not end", std::holds_alternative<vtest::TookTooLong>(end) && !vtest::exitedWith(end, 1), told(end));
    check("... is waited for as long as was said, not for ever", took >= 290ms && took < 20s);

    end = runProgram(self.parent_path() / "there is no such program.exe", {}, kPlenty);
    const auto* const never = std::get_if<vtest::NotStarted>(&end);
    check("one that is not there", never && never->why == ERROR_FILE_NOT_FOUND, told(end));
}

void given(const fs::path& self, const fs::path& folder) {
    const std::vector<std::wstring> hard = {L"plain", L"", L"two words", L" ", L"C:\\a folder\\", L"C:\\plain\\", L"say \"hello\"", L"\"", L"\\\"", L"\\\\\" \\", L"a\tb", L"\\\\server\\one\\\\two", L"%PATH% ^& | >x", L"\x0416\x00FC\x65E5"};
    std::wstring wanted;
    for (const std::wstring& one : hard) (wanted += one) += L'\n';
    const fs::path file = folder / "what it got.txt";
    std::vector<std::wstring> all = {L"write", file.wstring()};
    all.insert(all.end(), hard.begin(), hard.end());

    vtest::ProgramEnd end = vtest::runProgram(self, all, kPlenty);
    check("every argument arrives as it was given", vtest::exitedWith(end, 0) && textIn(file) == wanted + L"(none)\n", told(end) + ": " + narrow(textIn(file)));

    const std::vector<std::wstring> only = {L"write", file.wstring()};
    end = vtest::runProgram(self, only, kPlenty, vtest::ForTheChild{kVariable, L"a b=c"});
    check("the child gets its variable", vtest::exitedWith(end, 0) && textIn(file) == L"a b=c\n", narrow(textIn(file)));
    check("... and nobody else", variable(kVariable) == L"(none)");
    SetEnvironmentVariableW(kVariable, L"ours");
    vtest::runProgram(self, only, kPlenty);
    check("without one it has the variables of this program", textIn(file) == L"ours\n", narrow(textIn(file)));
    vtest::runProgram(self, only, kPlenty, vtest::ForTheChild{L"vt_only_child", L"theirs"});
    check("one of the same name takes the place of ours, however it is written", textIn(file) == L"theirs\n" && variable(kVariable) == L"ours", narrow(textIn(file)));
    SetEnvironmentVariableW(kVariable, nullptr);
}

void families(const fs::path& self, const fs::path& folder) {
    const fs::path file = folder / "number.txt";
    vtest::ProgramEnd end;
    DWORD id = 0;
    for (auto limit = 1s; !id && limit <= 32s; limit *= 2) {  // it needs time to start the other one; on a busy computer more
        end = vtest::runProgram(self, {L"family", file.wstring()}, limit);
        id = numberIn(file);
    }
    check("what an overrunning program has started is gone with it", std::holds_alternative<vtest::TookTooLong>(end) && id && !runs(id), told(end));
    fs::remove(file);
    end = vtest::runProgram(self, {L"leave", file.wstring()}, kPlenty);
    id = numberIn(file);
    check("... and what one that ended has left behind", vtest::exitedWith(end, 5) && id && !runs(id), told(end));
}

void leaks(const fs::path& self) {
    const auto each = [&] {
        vtest::runProgram(self, {L"code", L"3"}, kPlenty, vtest::ForTheChild{kVariable, L"1"});
        vtest::runProgram(self, {L"stay"}, 30ms);
        vtest::runProgram(self.parent_path() / "nothing.exe", {}, kPlenty);
    };
    each();  // Windows keeps a few of its own after the first time
    const DWORD before = handles();
    for (int i = 0; i < 12; ++i) each();
    const DWORD after = handles();
    check("no handle stays open", after <= before + 6, std::to_string(before) + " before, " + std::to_string(after) + " after");
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc > 1) return child(argc, argv);
    const fs::path self = vtest::thisProgram();
    const vtest::TempFolder folder("vinco runs");
    ends(self);
    given(self, folder.path());
    families(self, folder.path());
    leaks(self);
    return vtest::finish("runprogramtest");
}
