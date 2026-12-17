#include "xemu/loader/binary_loader.hpp"
#include "xemu/memory/ram.hpp"
#include <fstream>
#include <stdexcept>
namespace xemu {
std::vector<std::uint8_t> load_binary(const std::filesystem::path& path, Ram& ram, std::size_t address) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) throw std::runtime_error("file does not exist or is not a regular file");
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) throw std::runtime_error("cannot determine file size");
    if (size == 0) throw std::runtime_error("file is empty");
    if (address >= ram.size() || size > ram.size() - address) throw std::runtime_error("file does not fit in RAM");
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot open file");
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    if (!file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()))) throw std::runtime_error("cannot read complete file");
    // MSVC filebuf can report EOF for an unreadable appended byte. Check
    // the length on the open file without trying to read beyond the image.
    file.seekg(0, std::ios::end);
    if (!file || file.tellg() != std::streampos(static_cast<std::streamoff>(size)))
        throw std::runtime_error("file changed or read failed");
    ram.load(address, data);
    return data;
}
}
