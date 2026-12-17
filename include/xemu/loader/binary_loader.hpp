#pragma once
#include <filesystem>
#include <cstdint>
#include <vector>
#include <cstddef>
namespace xemu {
class Ram;
// Throws std::runtime_error on file or range errors; RAM is unchanged on failure.
std::vector<std::uint8_t> load_binary(const std::filesystem::path& path, Ram& ram, std::size_t address);
}
