#include "xemu/cpu/registers.hpp"
#include <stdexcept>

namespace xemu {
namespace {
std::uint8_t byte_register_code(Register8 reg) {
    const auto code = static_cast<std::uint8_t>(reg);
    if (code > static_cast<std::uint8_t>(Register8::BH)) {
        throw std::out_of_range("Invalid 8086 byte register");
    }
    return code;
}
}

std::uint16_t Registers8086::read(Register16 reg) const {
    return general_.at(static_cast<std::uint8_t>(reg));
}

std::uint8_t Registers8086::read(Register8 reg) const {
    const auto code = byte_register_code(reg);
    const auto shift = (code & 0x04u) != 0 ? 8u : 0u;
    return static_cast<std::uint8_t>((general_[code & 0x03u] >> shift) & 0xFFu);
}

std::uint16_t Registers8086::read(SegmentRegister reg) const {
    return segments_.at(static_cast<std::uint8_t>(reg));
}

void Registers8086::write(Register16 reg, std::uint16_t value) {
    general_.at(static_cast<std::uint8_t>(reg)) = value;
}

void Registers8086::write(Register8 reg, std::uint8_t value) {
    const auto code = byte_register_code(reg);
    const auto shift = (code & 0x04u) != 0 ? 8u : 0u;
    auto& word = general_[code & 0x03u];
    const auto mask = 0xFFu << shift;
    word = static_cast<std::uint16_t>((word & ~mask) | (static_cast<unsigned>(value) << shift));
}

void Registers8086::write(SegmentRegister reg, std::uint16_t value) {
    segments_.at(static_cast<std::uint8_t>(reg)) = value;
}
}
