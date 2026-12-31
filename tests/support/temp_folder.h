// A folder of its own for one test, gone with everything in it when the object goes (header only, standard library only).
// The name holds the process id and a number, so that two runs at the same time, or two folders in one run, never meet.
// No number comes twice in one run either: the thread that writes files (menu/late_writer.h) may still have one on the way to a folder that
// is gone, and a second folder of that name would begin with it.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <process.h>

namespace vtest {

class TempFolder {
public:
    explicit TempFolder(const std::string& name) {
        namespace fs = std::filesystem;
        for (int tries = 1; tries < 10000; ++tries) {
            const int n = ++last();
            fs::path p = fs::temp_directory_path() / (name + "-" + std::to_string(_getpid()) + "-" + std::to_string(n));
            std::error_code ec;
            if (fs::create_directory(p, ec)) { path_ = std::move(p); return; }
            if (ec) throw std::runtime_error("no temporary folder: " + ec.message());
        }
        throw std::runtime_error("no free name for a temporary folder");
    }
    ~TempFolder() {
        std::error_code ec;
        for (int i = 0; i < 20; ++i) {  // Windows can hold a file for a moment after the program that used it has ended
            std::filesystem::remove_all(path_, ec);
            if (!ec) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        std::printf("note  the temporary folder stays (%s): %s\n", ec.message().c_str(), path_.string().c_str());
    }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;

    const std::filesystem::path& path() const { return path_; }

    // Writes the bytes as they are and makes the folders in between. The answer is the whole path.
    std::filesystem::path put(const std::filesystem::path& relative, std::string_view text) const {
        const std::filesystem::path p = path_ / relative;
        std::filesystem::create_directories(p.parent_path());
        std::ofstream out(p, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.close();
        if (!out) throw std::runtime_error("cannot write " + p.string());
        return p;
    }
    // The bytes of a file; an empty text when it is not there.
    std::string read(const std::filesystem::path& relative) const {
        std::ifstream in(path_ / relative, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    }

private:
    static std::atomic<int>& last() { static std::atomic<int> n{0}; return n; }
    std::filesystem::path path_;
};

}  // namespace vtest
