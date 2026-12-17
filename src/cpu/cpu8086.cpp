#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/addressing.hpp"
#include "xemu/memory/memory_bus.hpp"

namespace xemu {
Cpu8086::Cpu8086(MemoryBus& bus) noexcept : bus_(bus) {
    reset();
}

void Cpu8086::reset() noexcept {
    registers_ = {};
    registers_.write(SegmentRegister::CS, 0xFFFF);
    flags_ = {};
    ip_ = 0;
    halted_ = false;
}

Registers8086& Cpu8086::registers() noexcept { return registers_; }
const Registers8086& Cpu8086::registers() const noexcept { return registers_; }
Flags8086& Cpu8086::flags() noexcept { return flags_; }
const Flags8086& Cpu8086::flags() const noexcept { return flags_; }

std::uint16_t Cpu8086::ip() const noexcept { return ip_; }
void Cpu8086::set_ip(std::uint16_t value) noexcept { ip_ = value; }

void Cpu8086::advance_ip(std::uint16_t amount) noexcept {
    ip_ = static_cast<std::uint16_t>(ip_ + amount);
}

std::uint32_t Cpu8086::instruction_address() const noexcept {
    return physical_address_8086(registers_.read(SegmentRegister::CS), ip_);
}

bool Cpu8086::halted() const noexcept { return halted_; }
void Cpu8086::set_halted(bool value) noexcept { halted_ = value; }

std::uint8_t Cpu8086::fetch8() {
    const auto value = bus_.read8(instruction_address());
    advance_ip();
    return value;
}

std::uint16_t Cpu8086::fetch16() {
    const auto low = fetch8();
    const auto high = fetch8();
    return static_cast<std::uint16_t>(low | (high << 8u));
}

void Cpu8086::push16(std::uint16_t value) {
    const auto sp = static_cast<std::uint16_t>(registers_.read(Register16::SP) - 2u);
    registers_.write(Register16::SP, sp);
    const auto ss = registers_.read(SegmentRegister::SS);
    // Word operands wrap at the segment boundary before physical translation.
    bus_.write8(physical_address_8086(ss, sp), static_cast<std::uint8_t>(value));
    bus_.write8(physical_address_8086(ss, static_cast<std::uint16_t>(sp + 1u)),
        static_cast<std::uint8_t>(value >> 8u));
}

std::uint16_t Cpu8086::pop16() {
    const auto sp = registers_.read(Register16::SP);
    const auto ss = registers_.read(SegmentRegister::SS);
    const auto low = bus_.read8(physical_address_8086(ss, sp));
    const auto high = bus_.read8(physical_address_8086(ss, static_cast<std::uint16_t>(sp + 1u)));
    registers_.write(Register16::SP, static_cast<std::uint16_t>(sp + 2u));
    return static_cast<std::uint16_t>(low | (high << 8u));
}
}
