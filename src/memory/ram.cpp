#include "xemu/memory/ram.hpp"
#include <algorithm>
#include <stdexcept>

namespace xemu {
Ram::Ram(std::size_t size) : bytes_(size, 0) {}
std::size_t Ram::size() const noexcept { return bytes_.size(); }
std::uint8_t Ram::read8(std::size_t address) const { return bytes_.at(address); }
void Ram::write8(std::size_t address, std::uint8_t value) { bytes_.at(address) = value; }
void Ram::clear() noexcept { std::fill(bytes_.begin(), bytes_.end(), std::uint8_t{0}); }
void Ram::load(std::size_t address, std::span<const std::uint8_t> data) {
    if (address > bytes_.size() || data.size() > bytes_.size() - address) {
        throw std::out_of_range("RAM load range is out of bounds");
    }
    if (!data.empty()) {
        std::copy(data.begin(), data.end(), bytes_.begin() + static_cast<std::vector<std::uint8_t>::difference_type>(address));
    }
}
}
