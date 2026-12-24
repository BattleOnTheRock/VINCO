// The helpers of the test programs, tried on themselves. Called without arguments; the program starts itself again for the cases
// that must fail. No game, no network, nothing left behind.
#include "support/check.h"
#include "support/imports.h"
#include "support/temp_folder.h"

#include <cstdlib>

static DWORD WINAPI stand() { return 4711; }

// Runs this program again with one word and gives its exit code and what it printed.
static int again(const char* self, const std::string& word, std::string* out) {
    const std::string line = "\"\"" + std::string(self) + "\" " + word + "\"";
    out->clear();
    FILE* p = _popen(line.c_str(), "r");
    if (!p) return -1;
    char buffer[512];
    while (std::fgets(buffer, sizeof buffer, p)) *out += buffer;
    return _pclose(p);
}

int main(int count, char** args) {
    if (count == 2) {
        const std::string word = args[1];
        if (word == "none") return vtest::finish("child");
        if (word == "skip") return vtest::skip("child", "no such thing here");
        if (word == "fail") { check("good", true, "never shown"); check("bad", false, "the detail"); check("worse", true, [] { return std::string("asked in vain"); }); int n = 1; check("worst", ++n == 3, [&] { return "n is " + std::to_string(n); }); return vtest::finish("child"); }
        if (word == "good") { check("good", true, "never shown"); return vtest::finish("child"); }
        return 2;
    }
    std::string out;
    check("a run without a check fails", again(args[0], "none", &out) == 1 && out.find("nothing was checked") != std::string::npos, out);
    check("a failed check gives exit code 1", again(args[0], "fail", &out) == 1, out);
    check("the detail stands only behind the failed one", out.find("FAIL  bad  -> the detail") != std::string::npos && out.find("never shown") == std::string::npos, out);
    check("a detail that is a function is asked for after the condition, and only when it failed", out.find("FAIL  worst  -> n is 2") != std::string::npos && out.find("in vain") == std::string::npos, out);
    check("both numbers are in the last line", out.find("child: FAIL, 2 passed, 2 failed") != std::string::npos, out);
    check("a good run gives exit code 0", again(args[0], "good", &out) == 0 && out.find("child: PASS, 1 passed, 0 failed") != std::string::npos, out);
    check("a skipped run says so and gives 0", again(args[0], "skip", &out) == 0 && out.find("SKIPPED") != std::string::npos, out);
    check("wrong usage gives 2", again(args[0], "nonsense", &out) == 2, out);

    std::filesystem::path was;
    {
        vtest::TempFolder a("vinco-support"), b("vinco-support");
        was = a.path();
        check("two folders of one name are two", a.path() != b.path());
        a.put("one/two/three.txt", std::string("a\r\nb\0c", 6));
        check("bytes stay as they are", a.read("one/two/three.txt") == std::string("a\r\nb\0c", 6));
        a.put("one/two/three.txt", "x");
        check("a second writing replaces the first", a.read("one/two/three.txt") == "x");
        check("a missing file is an empty text", a.read("nothing").empty());
        check("folders with letters of other languages", !a.put(L"Men\u00fc/\u00d8.txt", "y").empty() && a.read(L"Men\u00fc/\u00d8.txt") == "y");
    }
    check("the folder is gone afterwards", !std::filesystem::exists(was));

    HMODULE self = GetModuleHandleW(nullptr);
    void* before = nullptr;
    check("an import of ours is found", vtest::redirectImport(self, "kernel32.dll", "GetCurrentProcessId", reinterpret_cast<void*>(&stand), &before));
    check("the call goes to the stand-in", GetCurrentProcessId() == 4711);
    using Id = DWORD(WINAPI*)();
    check("the function itself is untouched", reinterpret_cast<Id>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentProcessId"))() != 4711);
    void* second = nullptr;
    check("it goes back", vtest::redirectImport(self, "KERNEL32.DLL", "GetCurrentProcessId", before, &second) && second == reinterpret_cast<void*>(&stand) && GetCurrentProcessId() != 4711);
    check("the name of the function counts exactly", !vtest::redirectImport(self, "kernel32.dll", "getcurrentprocessid", before, nullptr));
    check("a DLL that is not imported", !vtest::redirectImport(self, "nothing.dll", "GetCurrentProcessId", before, nullptr));
    check("no module", !vtest::redirectImport(nullptr, "kernel32.dll", "GetCurrentProcessId", before, nullptr));
    return vtest::finish("supporttest");
}
