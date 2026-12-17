#include "xemu/loader/binary_loader.hpp"
#include "xemu/memory/ram.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace fs = std::filesystem;

int main() try {
    const auto dir = fs::temp_directory_path() / (L"xemu-loader-" + std::to_wstring(GetCurrentProcessId()));
    const auto path = dir / L"image \u0442\u03a9.bin";
    if (!fs::create_directory(dir)) throw std::runtime_error("temporary directory already exists");
    int count = 0;
    auto check = [&](bool ok, const char* name) {
        if (!ok) throw std::runtime_error(name);
        std::cout << "PASS " << name << '\n';
        ++count;
    };
    try {
        auto write = [&](const std::string& bytes) {
            std::ofstream file;
            file.exceptions(std::ios::failbit | std::ios::badbit);
            file.open(path, std::ios::binary | std::ios::trunc);
            file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            file.close();
        };
        xemu::Ram ram(8);
        auto failure = [&](const fs::path& input, std::size_t address) -> std::string {
            const auto before = ram;
            try {
                (void)xemu::load_binary(input, ram, address);
            } catch (const std::runtime_error& e) {
                for (std::size_t i = 0; i < ram.size(); ++i) {
                    if (ram.read8(i) != before.read8(i)) throw std::runtime_error("partial load");
                }
                return e.what();
            }
            throw std::runtime_error("load unexpectedly succeeded");
        };

        write("\x12\x34");
        ram.write8(7, 0xAA);
        const auto data = xemu::load_binary(path, ram, 6);
        check(data == std::vector<std::uint8_t>{0x12, 0x34}, "Unicode path and image");
        check(ram.read8(6) == 0x12 && ram.read8(7) == 0x34, "exact end of RAM");
        ram.write8(7, 0xAA);
        check(failure(path, 7) == "file does not fit in RAM", "range straddles RAM end");
        check(failure(path, 8) == "file does not fit in RAM", "start at RAM end");
        check(failure(path, std::numeric_limits<std::size_t>::max()) == "file does not fit in RAM", "SIZE_MAX");
        write(std::string(9, '\0'));
        check(failure(path, 0) == "file does not fit in RAM", "oversized file");

        write("X");
        auto open_handle = [&](DWORD sharing) {
            const auto handle = CreateFileW(path.c_str(), GENERIC_READ, sharing, nullptr,
                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("CreateFileW failed");
            return std::unique_ptr<void, decltype(&CloseHandle)>(handle, CloseHandle);
        };
        {
            const auto locked = open_handle(0);
            check(!std::ifstream(path, std::ios::binary), "exclusive handle blocks independent open");
            check(failure(path, 0) == "cannot open file", "sharing violation");
        }
        {
            // Allow the loader to open a second handle but deny the actual read.
            const auto shared = open_handle(FILE_SHARE_READ | FILE_SHARE_WRITE);
            if (!LockFile(shared.get(), 0, 0, 1, 0)) throw std::runtime_error("LockFile failed");
            check(failure(path, 0) == "cannot read complete file", "read failure after successful open");
            if (!UnlockFile(shared.get(), 0, 0, 1, 0)) throw std::runtime_error("UnlockFile failed");
        }
        write(std::string("\0\r\n\x1A\xFF", 5));
        const auto raw = xemu::load_binary(path, ram, 0);
        check(raw == std::vector<std::uint8_t>{0, 13, 10, 26, 255} && ram.read8(4) == 255,
            "binary mode preserves NUL, CRLF, DOS EOF and FF");
        write("");
        check(failure(path, 0) == "file is empty", "empty file");
        fs::remove(path);
        check(failure(path, 0) == "file does not exist or is not a regular file", "missing file");
        check(failure(dir, 0) == "file does not exist or is not a regular file", "directory");
        check(data == std::vector<std::uint8_t>{0x12, 0x34}, "retained image after RAM and file changes");
        fs::remove(dir);
    } catch (...) {
        std::error_code ec;
        fs::remove(path, ec);
        fs::remove(dir, ec);
        if (ec) std::cerr << "Cleanup failed: " << ec.message() << '\n';
        throw;
    }
    std::cout << count << " loader scenarios passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
