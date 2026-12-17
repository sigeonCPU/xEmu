#include "cpu_test_suite.hpp"
#include "xemu/cpu/registers.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace {
using xemu::Register8;
using xemu::Register16;
using xemu::Registers8086;
using xemu::SegmentRegister;
using xemu::test::check;
using xemu::test::check_out_of_range;

constexpr std::array words{
    Register16::AX, Register16::CX, Register16::DX, Register16::BX,
    Register16::SP, Register16::BP, Register16::SI, Register16::DI
};
constexpr std::array bytes{
    Register8::AL, Register8::CL, Register8::DL, Register8::BL,
    Register8::AH, Register8::CH, Register8::DH, Register8::BH
};
constexpr std::array segments{
    SegmentRegister::ES, SegmentRegister::CS, SegmentRegister::SS, SegmentRegister::DS
};
constexpr std::array<std::uint16_t, 8> word_values{
    0x1234, 0x5678, 0x9ABC, 0xDEF0, 0x1357, 0x2468, 0xACE1, 0xBDF2
};
constexpr std::array<std::uint8_t, 8> byte_values{0x34, 0x78, 0xBC, 0xF0, 0x12, 0x56, 0x9A, 0xDE};

Registers8086 sample_registers() {
    Registers8086 regs;
    for (std::size_t index = 0; index < words.size(); ++index) {
        regs.write(words[index], word_values[index]);
    }
    return regs;
}
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("all 256 values in each byte view preserve the other seven views", [] {
        for (const auto selected : bytes) {
            for (unsigned value = 0; value < 256; ++value) {
                auto regs = sample_registers();
                regs.write(selected, static_cast<std::uint8_t>(value));
                for (std::size_t i = 0; i < bytes.size(); ++i) {
                    check(regs.read(bytes[i]) == (bytes[i] == selected ? value : byte_values[i]),
                        "byte write or sibling preservation");
                }
                for (std::size_t i = 0; i < 4; ++i) {
                    const unsigned low = selected == bytes[i] ? value : byte_values[i];
                    const unsigned high = selected == bytes[i + 4] ? value : byte_values[i + 4];
                    check(regs.read(words[i]) == high * 256 + low, "incorrect word after partial write");
                }
            }
        }
    });
    suite.scenario("word register read, write and ModR/M codes", [] {
        const auto regs = sample_registers();
        for (std::size_t code = 0; code < words.size(); ++code) {
            check(regs.read(words[code]) == word_values[code], "word register value");
            check(static_cast<Register16>(code) == words[code], "word register code");
        }
    });
    suite.scenario("general registers are independent", [] {
        for (const auto modified : words) {
            auto regs = sample_registers();
            regs.write(modified, 0xFFFF);
            for (std::size_t index = 0; index < words.size(); ++index) {
                const auto expected = words[index] == modified ? 0xFFFF : word_values[index];
                check(regs.read(words[index]) == expected, "word write affects another register");
            }
        }
    });
    suite.scenario("byte register reads and ModR/M codes", [] {
        const auto regs = sample_registers();
        for (std::size_t code = 0; code < bytes.size(); ++code) {
            check(regs.read(bytes[code]) == byte_values[code], "byte register value");
            check(static_cast<Register8>(code) == bytes[code], "byte register code");
        }
    });
    suite.scenario("low byte writes preserve the high byte", [] {
        auto regs = sample_registers();
        constexpr std::array<std::uint8_t, 4> values{0xFF, 0xEE, 0xDD, 0xCC};
        constexpr std::array<std::uint16_t, 4> expected{0x12FF, 0x56EE, 0x9ADD, 0xDECC};
        for (std::size_t index = 0; index < expected.size(); ++index) {
            regs.write(bytes[index], values[index]);
        }
        for (std::size_t index = 0; index < expected.size(); ++index) {
            check(regs.read(words[index]) == expected[index], "low byte write");
        }
    });
    suite.scenario("high byte writes preserve the low byte", [] {
        auto regs = sample_registers();
        constexpr std::array<std::uint8_t, 4> values{0xAB, 0xCD, 0xEF, 0x01};
        constexpr std::array<std::uint16_t, 4> expected{0xAB34, 0xCD78, 0xEFBC, 0x01F0};
        for (std::size_t index = 0; index < expected.size(); ++index) {
            regs.write(bytes[index + 4], values[index]);
        }
        for (std::size_t index = 0; index < expected.size(); ++index) {
            check(regs.read(words[index]) == expected[index], "high byte write");
        }
    });
    suite.scenario("word write updates both byte views", [] {
        auto regs = sample_registers();
        for (std::size_t index = 0; index < 4; ++index) {
            regs.write(words[index], 0xFEDC);
            check(regs.read(bytes[index]) == 0xDC, "updated low byte");
            check(regs.read(bytes[index + 4]) == 0xFE, "updated high byte");
        }
    });
    suite.scenario("segment register read, write and encoding", [] {
        auto regs = sample_registers();
        constexpr std::array<std::uint16_t, 4> values{0x1111, 0x2222, 0x3333, 0x4444};
        for (std::size_t code = 0; code < segments.size(); ++code) {
            regs.write(segments[code], values[code]);
        }
        for (std::size_t code = 0; code < segments.size(); ++code) {
            check(regs.read(segments[code]) == values[code], "segment register value");
            check(static_cast<SegmentRegister>(code) == segments[code], "segment register code");
        }
        for (std::size_t index = 0; index < words.size(); ++index) {
            check(regs.read(words[index]) == word_values[index], "segment write affects a general register");
        }
    });
    suite.scenario("invalid word register identifiers", [] {
        auto regs = sample_registers();
        for (const auto code : {8, 255}) {
            const auto reg = static_cast<Register16>(code);
            check_out_of_range([&] { (void)regs.read(reg); });
            check_out_of_range([&] { regs.write(reg, 0xFFFF); });
        }
        check(regs.read(Register16::AX) == 0x1234, "invalid write changed AX");
    });
    suite.scenario("invalid byte register identifiers", [] {
        auto regs = sample_registers();
        for (const auto code : {8, 255}) {
            const auto reg = static_cast<Register8>(code);
            check_out_of_range([&] { (void)regs.read(reg); });
            check_out_of_range([&] { regs.write(reg, 0xFF); });
        }
        check(regs.read(Register16::AX) == 0x1234, "invalid byte write changed AX");
    });
    suite.scenario("invalid segment register identifiers", [] {
        Registers8086 regs;
        for (const auto code : {4, 255}) {
            const auto reg = static_cast<SegmentRegister>(code);
            check_out_of_range([&] { (void)regs.read(reg); });
            check_out_of_range([&] { regs.write(reg, 0xFFFF); });
        }
        check(regs.read(SegmentRegister::ES) == 0, "invalid segment write changed ES");
    });
    return suite.result();
}
