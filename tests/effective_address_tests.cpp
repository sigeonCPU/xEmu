#include "cpu_test_suite.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/cpu/effective_address.hpp"
#include "xemu/cpu/modrm.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace {
using namespace xemu;
using xemu::test::check;
using Seg = SegmentRegister;

Registers8086 test_registers() {
    Registers8086 registers;
    registers.write(Register16::BX, 0x1010);
    registers.write(Register16::BP, 0x2020);
    registers.write(Register16::SI, 0x0103);
    registers.write(Register16::DI, 0x0205);
    registers.write(Seg::DS, 0x1000);
    registers.write(Seg::SS, 0x2000);
    return registers;
}

EffectiveAddress8086 address(std::uint8_t modrm, std::uint16_t displacement, const Registers8086& registers) {
    return calculate_effective_address_8086({decode_modrm_8086(modrm), displacement}, registers);
}

void check_address(const EffectiveAddress8086& actual, const EffectiveAddress8086& expected) {
    check(actual.offset == expected.offset, "effective offset");
    check(actual.segment_register == expected.segment_register, "default segment register");
    check(actual.segment == expected.segment, "segment value in the logical address");
    check(actual.physical_address == expected.physical_address, "physical address");
}

void check_register_rejected(std::uint8_t modrm, const Registers8086& registers) {
    try {
        static_cast<void>(address(modrm, 0, registers));
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected std::invalid_argument for a register operand");
}
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("all 256 ModR/M encodings produce the expected address or reject the register operand", [] {
        const auto registers = test_registers();
        constexpr std::uint16_t offsets[3][8]{
            {0x1113, 0x1215, 0x2123, 0x2225, 0x0103, 0x0205, 0x3456, 0x1010},
            {0x10F3, 0x11F5, 0x2103, 0x2205, 0x00E3, 0x01E5, 0x2000, 0x0FF0},
            {0xFE13, 0xFF15, 0x0E23, 0x0F25, 0xEE03, 0xEF05, 0x0D20, 0xFD10}
        };
        constexpr Seg segments[3][8]{
            {Seg::DS, Seg::DS, Seg::SS, Seg::SS, Seg::DS, Seg::DS, Seg::DS, Seg::DS},
            {Seg::DS, Seg::DS, Seg::SS, Seg::SS, Seg::DS, Seg::DS, Seg::SS, Seg::DS},
            {Seg::DS, Seg::DS, Seg::SS, Seg::SS, Seg::DS, Seg::DS, Seg::SS, Seg::DS}
        };
        constexpr std::uint16_t displacements[3][8]{
            {0, 0, 0, 0, 0, 0, 0x3456, 0},
            {0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0},
            {0xED00, 0xED00, 0xED00, 0xED00, 0xED00, 0xED00, 0xED00, 0xED00}
        };
        for (unsigned mod = 0; mod < 3; ++mod) {
            for (unsigned rm = 0; rm < 8; ++rm) {
                const auto offset = offsets[mod][rm];
                const auto segment_register = segments[mod][rm];
                const bool use_ss = segment_register == Seg::SS;
                const std::uint16_t segment = use_ss ? 0x2000 : 0x1000;
                const std::uint32_t physical = (use_ss ? 0x20000u : 0x10000u) + offset;
                for (unsigned reg = 0; reg < 8; ++reg) {
                    // The same expected address must hold for every REG code.
                    const auto byte = static_cast<std::uint8_t>(64 * mod + 8 * reg + rm);
                    check_address(address(byte, displacements[mod][rm], registers),
                        {offset, segment_register, segment, physical});
                }
            }
        }
        for (unsigned byte = 0xC0; byte <= 0xFF; ++byte) {
            check_register_rejected(static_cast<std::uint8_t>(byte), registers);
        }
    });
    suite.scenario("disp8 boundaries extend with sign before addition", [] {
        const auto registers = test_registers();
        constexpr std::uint8_t raw[]{0x00, 0x01, 0x7F, 0x80, 0xFF};
        constexpr std::uint16_t offsets[]{0x1010, 0x1011, 0x108F, 0x0F90, 0x100F};
        for (std::size_t i = 0; i < 5; ++i) {
            check_address(address(0x47, raw[i], registers), {offsets[i], Seg::DS, 0x1000, 0x10000u + offsets[i]});
        }
    });
    suite.scenario("disp16 boundaries contribute all 16 bits modulo 65536", [] {
        const auto registers = test_registers();
        constexpr std::uint16_t raw[]{0x0000, 0x0001, 0x7FFF, 0x8000, 0xFFFF};
        constexpr std::uint16_t offsets[]{0x1010, 0x1011, 0x900F, 0x9010, 0x100F};
        for (std::size_t i = 0; i < 5; ++i) {
            check_address(address(0x87, raw[i], registers), {offsets[i], Seg::DS, 0x1000, 0x10000u + offsets[i]});
        }
    });
    suite.scenario("direct addressing preserves both endpoint offsets and uses DS with nonzero BP", [] {
        const auto registers = test_registers();
        check_address(address(0x06, 0x0000, registers), {0x0000, Seg::DS, 0x1000, 0x10000});
        check_address(address(0x06, 0xFFFF, registers), {0xFFFF, Seg::DS, 0x1000, 0x1FFFF});
    });
    suite.scenario("all BP forms select SS even when BP is zero", [] {
        auto registers = test_registers();
        registers.write(Register16::BP, 0);
        check_address(address(0x02, 0, registers), {0x0103, Seg::SS, 0x2000, 0x20103});
        check_address(address(0x03, 0, registers), {0x0205, Seg::SS, 0x2000, 0x20205});
        check_address(address(0x46, 0, registers), {0x0000, Seg::SS, 0x2000, 0x20000});
    });
    suite.scenario("BX plus SI and BP plus DI wrap before segment translation", [] {
        auto registers = test_registers();
        registers.write(Register16::BX, 0xFFFF);
        registers.write(Register16::SI, 0x0002);
        registers.write(Register16::BP, 0xFFF0);
        registers.write(Register16::DI, 0x1030);
        check_address(address(0x00, 0, registers), {0x0001, Seg::DS, 0x1000, 0x10001});
        check_address(address(0x03, 0, registers), {0x1020, Seg::SS, 0x2000, 0x21020});
    });
    suite.scenario("negative and positive displacements wrap across opposite offset boundaries", [] {
        auto registers = test_registers();
        registers.write(Register16::BX, 0x0000);
        check_address(address(0x47, 0xFF, registers), {0xFFFF, Seg::DS, 0x1000, 0x1FFFF});
        registers.write(Register16::BX, 0xFFFE);
        check_address(address(0x47, 0x7F, registers), {0x007D, Seg::DS, 0x1000, 0x1007D});
    });
    suite.scenario("physical and offset wrapping can occur separately or together", [] {
        auto registers = test_registers();
        registers.write(Seg::DS, 0xFFFF);
        check_address(address(0x06, 0x000F, registers), {0x000F, Seg::DS, 0xFFFF, 0xFFFFF});
        check_address(address(0x06, 0x0010, registers), {0x0010, Seg::DS, 0xFFFF, 0x00000});
        registers.write(Register16::BX, 0xFFFF);
        registers.write(Register16::SI, 0x0002);
        check_address(address(0x00, 0, registers), {0x0001, Seg::DS, 0xFFFF, 0xFFFF1});
        registers.write(Register16::SI, 0x0011);
        check_address(address(0x00, 0, registers), {0x0010, Seg::DS, 0xFFFF, 0x00000});
    });
    suite.scenario("all 256 disp8 encodings for each of BX, BP and BP plus DI", [] {
        auto registers = test_registers();
        registers.write(Register16::BX, 0xFFFF);
        registers.write(Register16::BP, 0);
        registers.write(Register16::DI, 0xFFFE);

        std::uint16_t bx_offset = 0xFF7F;
        std::uint16_t bp_offset = 0xFF80;
        std::uint16_t bp_di_offset = 0xFF7E;
        // Start at disp8=-128 and step through consecutive offsets, wrapping at FFFF.
        for (unsigned i = 0; i < 256; ++i) {
            const auto raw = static_cast<std::uint8_t>(0x80u + i);
            check_address(address(0x47, raw, registers), {bx_offset, Seg::DS, 0x1000, 0x10000u + bx_offset});
            check_address(address(0x46, raw, registers), {bp_offset, Seg::SS, 0x2000, 0x20000u + bp_offset});
            check_address(address(0x43, raw, registers), {bp_di_offset, Seg::SS, 0x2000, 0x20000u + bp_di_offset});
            ++bx_offset;
            ++bp_offset;
            ++bp_di_offset;
        }
    });
    suite.scenario("address calculation from fetched bytes preserves CPU state and all RAM", [] {
        Ram ram;
        MemoryBus bus(ram);
        Cpu8086 cpu(bus);
        constexpr std::array words{Register16::AX, Register16::CX, Register16::DX, Register16::BX,
            Register16::SP, Register16::BP, Register16::SI, Register16::DI};
        constexpr std::array<std::uint16_t, 8> values{0x1001, 0x2002, 0x3003, 0x4004, 0x5005, 0x6006, 0x7007, 0x8008};
        constexpr std::array segments{Seg::ES, Seg::CS, Seg::SS, Seg::DS};
        constexpr std::array<std::uint16_t, 4> segment_values{0x0100, 0x1200, 0x2300, 0x3400};
        for (std::size_t i = 0; i < words.size(); ++i) {
            cpu.registers().write(words[i], values[i]);
        }
        for (std::size_t i = 0; i < segments.size(); ++i) {
            cpu.registers().write(segments[i], segment_values[i]);
        }
        cpu.set_ip(0x1234);
        cpu.flags().write(0x08D5);
        cpu.set_halted(true);
        constexpr std::array<std::uint8_t, 2> bytes{0x43, 0x80};
        ram.load(0x13234, bytes);
        ram.write8(0x30F8E, 0xA5);
        ram.write8(0xFFFFF, 0x5A);
        const auto fetched = fetch_modrm_8086(cpu);
        const Cpu8086& state = cpu;
        const auto flags = state.flags().read();
        const auto before = ram;

        check_address(calculate_effective_address_8086(fetched, state.registers()), {0xDF8E, Seg::SS, 0x2300, 0x30F8E});
        check_register_rejected(0xC6, state.registers());
        check(state.ip() == 0x1236 && state.flags().read() == flags && state.halted(), "IP, FLAGS or halted state changed");
        for (std::size_t i = 0; i < words.size(); ++i) {
            check(state.registers().read(words[i]) == values[i], "general register changed");
        }
        for (std::size_t i = 0; i < segments.size(); ++i) {
            check(state.registers().read(segments[i]) == segment_values[i], "segment register changed");
        }
        check(ram.size() == before.size(), "RAM size changed");
        for (std::size_t i = 0; i < before.size(); ++i) {
            check(ram.read8(i) == before.read8(i), "RAM changed");
        }
    });
    return suite.result();
}
