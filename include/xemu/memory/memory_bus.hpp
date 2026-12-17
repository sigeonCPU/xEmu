#pragma once
#include <cstdint>
#include "xemu/memory/ram.hpp"

namespace xemu {
// RAM must outlive the bus and cover the entire 8086 address space.
class MemoryBus {
public:
    explicit MemoryBus(Ram& ram);
    [[nodiscard]] std::uint8_t read8(std::uint32_t address) const;
    void write8(std::uint32_t address, std::uint8_t value);
    [[nodiscard]] std::uint16_t read16(std::uint32_t address) const;
    void write16(std::uint32_t address, std::uint16_t value);
private:
    Ram& ram_;
};
}
