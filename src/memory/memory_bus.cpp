#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/addressing.hpp"
#include <stdexcept>

namespace xemu {
MemoryBus::MemoryBus(Ram& ram) : ram_(ram) {
    if (ram.size() < static_cast<std::size_t>(address_mask_8086) + 1u) {
        throw std::invalid_argument("8086 memory bus requires at least 1 MiB of RAM");
    }
}
std::uint8_t MemoryBus::read8(std::uint32_t address) const {
    return ram_.read8(address & address_mask_8086);
}
void MemoryBus::write8(std::uint32_t address, std::uint8_t value) {
    ram_.write8(address & address_mask_8086, value);
}
std::uint16_t MemoryBus::read16(std::uint32_t address) const {
    const auto low = static_cast<std::uint16_t>(read8(address));
    const auto high = static_cast<std::uint16_t>(read8(address + 1u));
    return static_cast<std::uint16_t>(low | (high << 8u));
}
void MemoryBus::write16(std::uint32_t address, std::uint16_t value) {
    write8(address, static_cast<std::uint8_t>(value & 0xFFu));
    write8(address + 1u, static_cast<std::uint8_t>(value >> 8u));
}
}
