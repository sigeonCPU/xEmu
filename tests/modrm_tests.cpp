#include "cpu_test_suite.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/cpu/modrm.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace {
using namespace xemu;
using xemu::test::check;
using Form = EffectiveAddressForm8086;
using Disp = DisplacementKind8086;
using Kind = ModRMOperandKind;

constexpr std::uint32_t code_address = 0x12000;

struct Machine {
    Ram ram;
    MemoryBus bus{ram};
    Cpu8086 cpu{bus};

    Machine() {
        cpu.registers().write(SegmentRegister::CS, 0x1200);
    }
};

void check_input(bool condition, const char* message, unsigned input) {
    if (!condition) {
        throw std::runtime_error(std::string(message) + " for input " + std::to_string(input));
    }
}
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("all 256 ModR/M bytes match the 8086 encoding tables", [] {
        constexpr Form forms[4][8]{
            {Form::BxSi, Form::BxDi, Form::BpSi, Form::BpDi, Form::Si, Form::Di, Form::DirectAddress16, Form::Bx},
            {Form::BxSi, Form::BxDi, Form::BpSi, Form::BpDi, Form::Si, Form::Di, Form::Bp, Form::Bx},
            {Form::BxSi, Form::BxDi, Form::BpSi, Form::BpDi, Form::Si, Form::Di, Form::Bp, Form::Bx},
            {Form::None, Form::None, Form::None, Form::None, Form::None, Form::None, Form::None, Form::None}
        };
        constexpr Disp displacements[4][8]{
            {Disp::None, Disp::None, Disp::None, Disp::None, Disp::None, Disp::None, Disp::DirectAddress16, Disp::None},
            {Disp::Disp8, Disp::Disp8, Disp::Disp8, Disp::Disp8, Disp::Disp8, Disp::Disp8, Disp::Disp8, Disp::Disp8},
            {Disp::Disp16, Disp::Disp16, Disp::Disp16, Disp::Disp16, Disp::Disp16, Disp::Disp16, Disp::Disp16, Disp::Disp16},
            {Disp::None, Disp::None, Disp::None, Disp::None, Disp::None, Disp::None, Disp::None, Disp::None}
        };
        constexpr unsigned sizes[4][8]{
            {0, 0, 0, 0, 0, 0, 2, 0}, {1, 1, 1, 1, 1, 1, 1, 1},
            {2, 2, 2, 2, 2, 2, 2, 2}, {0, 0, 0, 0, 0, 0, 0, 0}
        };
        constexpr Kind kinds[]{Kind::Memory, Kind::Memory, Kind::Memory, Kind::Register};
        unsigned byte = 0;
        for (unsigned mod = 0; mod < 4; ++mod) {
            for (unsigned reg = 0; reg < 8; ++reg) {
                for (unsigned rm = 0; rm < 8; ++rm, ++byte) {
                    const auto decoded = decode_modrm_8086(static_cast<std::uint8_t>(byte));
                    check_input(decoded.mod == mod && decoded.reg == reg && decoded.rm == rm, "incorrect fields", byte);
                    check_input(decoded.operand_kind() == kinds[mod], "incorrect operand kind", byte);
                    check_input(decoded.address_form == forms[mod][rm], "incorrect address form", byte);
                    check_input(decoded.displacement_kind == displacements[mod][rm], "incorrect displacement kind", byte);
                    check_input(decoded.displacement_size() == sizes[mod][rm], "incorrect displacement size", byte);
                }
            }
        }
    });
    suite.scenario("R/M 110 distinguishes direct addressing, BP with either displacement and register mode", [] {
        const auto direct = decode_modrm_8086(0x06);
        check(direct.address_form == Form::DirectAddress16 && direct.displacement_kind == Disp::DirectAddress16,
            "MOD 00 R/M 110 must be direct");
        const auto bp8 = decode_modrm_8086(0x46);
        check(bp8.address_form == Form::Bp && bp8.displacement_kind == Disp::Disp8, "MOD 01 R/M 110 must be BP with disp8");
        const auto bp16 = decode_modrm_8086(0x86);
        check(bp16.address_form == Form::Bp && bp16.displacement_kind == Disp::Disp16, "MOD 10 R/M 110 must be BP with disp16");
        const auto reg = decode_modrm_8086(0xC6);
        check(reg.operand_kind() == Kind::Register && reg.rm == 6 && reg.displacement_size() == 0,
            "MOD 11 R/M 110 must be a register code");
    });
    suite.scenario("all 256 disp8 encodings preserve the byte and sign-extend", [] {
        Machine machine;
        machine.ram.write8(code_address, 0x78);
        for (std::int32_t expected = -128; expected <= 127; ++expected) {
            const auto byte = static_cast<std::uint8_t>(expected);
            machine.ram.write8(code_address + 1, byte);
            machine.cpu.set_ip(0);
            const auto fetched = fetch_modrm_8086(machine.cpu);
            check_input(fetched.decoded.displacement_kind == Disp::Disp8 && machine.cpu.ip() == 2,
                "disp8 fetch length or classification", byte);
            check_input(fetched.raw_displacement == byte, "disp8 raw byte", byte);
            check_input(fetched.displacement_value() == expected, "disp8 sign extension", byte);
        }
    });
    suite.scenario("disp16 preserves little-endian words through FFFF", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 15> bytes{
            0x86, 0x00, 0x00, 0x86, 0x01, 0x00, 0x86, 0xFF, 0x7F, 0x86, 0x00, 0x80, 0x86, 0xFF, 0xFF
        };
        constexpr std::array<std::uint16_t, 5> expected{0x0000, 0x0001, 0x7FFF, 0x8000, 0xFFFF};
        machine.ram.load(code_address, bytes);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            const auto fetched = fetch_modrm_8086(machine.cpu);
            check(fetched.decoded.displacement_kind == Disp::Disp16, "expected disp16");
            check(fetched.raw_displacement == expected[i] && fetched.displacement_value() == expected[i],
                "disp16 value or byte order");
            check(machine.cpu.ip() == 3 * (i + 1), "IP after disp16");
        }
    });
    suite.scenario("direct addresses preserve 0000 and FFFF as unsigned words", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 6> bytes{0x06, 0x00, 0x00, 0x06, 0xFF, 0xFF};
        machine.ram.load(code_address, bytes);
        for (const auto expected : {0x0000, 0xFFFF}) {
            const auto fetched = fetch_modrm_8086(machine.cpu);
            check(fetched.decoded.address_form == Form::DirectAddress16 &&
                fetched.decoded.displacement_kind == Disp::DirectAddress16, "expected a direct address");
            check(fetched.raw_displacement == expected && fetched.displacement_value() == expected, "direct address value");
        }
        check(machine.cpu.ip() == 6, "IP after two direct operands");
    });
    suite.scenario("memory and register forms without displacement consume only the ModR/M byte", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 3> bytes{0x2B, 0xFE, 0xA5};
        machine.ram.load(code_address, bytes);
        const auto memory = fetch_modrm_8086(machine.cpu);
        check(memory.decoded.address_form == Form::BpDi && memory.decoded.reg == 5, "memory form or REG");
        check(memory.raw_displacement == 0 && memory.displacement_value() == 0 && machine.cpu.ip() == 1,
            "memory form consumed a displacement");
        const auto reg = fetch_modrm_8086(machine.cpu);
        check(reg.decoded.operand_kind() == Kind::Register && reg.decoded.rm == 6 && reg.decoded.reg == 7,
            "register form or code");
        check(reg.raw_displacement == 0 && reg.displacement_value() == 0 && machine.cpu.ip() == 2,
            "register form consumed a displacement");
    });
    suite.scenario("disp8 starts at CS:0000 after ModR/M at CS:FFFF", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFF);
        machine.ram.write8(0x21FFF, 0x40);
        machine.ram.write8(0x22000, 0x01);
        machine.ram.write8(code_address, 0x80);
        const auto fetched = fetch_modrm_8086(machine.cpu);
        check(fetched.raw_displacement == 0x80 && fetched.displacement_value() == -128, "disp8 after IP wrap");
        check(machine.cpu.ip() == 1, "IP after wrapped disp8");
    });
    suite.scenario("disp16 uses CS:FFFF and CS:0000 across IP wrap", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFE);
        machine.ram.write8(0x21FFE, 0x80);
        machine.ram.write8(0x21FFF, 0xCD);
        machine.ram.write8(0x22000, 0x99);
        machine.ram.write8(code_address, 0xAB);
        const auto fetched = fetch_modrm_8086(machine.cpu);
        check(fetched.raw_displacement == 0xABCD && fetched.displacement_value() == 0xABCD, "disp16 across IP wrap");
        check(machine.cpu.ip() == 1, "IP after wrapped disp16");
    });
    suite.scenario("a direct address crosses the 20-bit physical boundary", [] {
        Machine machine;
        machine.cpu.registers().write(SegmentRegister::CS, 0xFFFF);
        machine.cpu.set_ip(0x000E);
        machine.ram.write8(0xFFFFE, 0x06);
        machine.ram.write8(0xFFFFF, 0x78);
        machine.ram.write8(0x00000, 0x56);
        const auto fetched = fetch_modrm_8086(machine.cpu);
        check(fetched.raw_displacement == 0x5678 && fetched.displacement_value() == 0x5678, "physical wrap of address word");
        check(machine.cpu.ip() == 0x0011, "IP after physical wrap");
    });
    suite.scenario("stream decode preserves registers, FLAGS, halt state and all RAM", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        constexpr std::array<std::uint8_t, 10> bytes{0x00, 0x46, 0xFF, 0x86, 0x34, 0x12, 0x06, 0xCD, 0xAB, 0xFF};
        machine.ram.load(code_address, bytes);
        constexpr std::array words{Register16::AX, Register16::CX, Register16::DX, Register16::BX,
            Register16::SP, Register16::BP, Register16::SI, Register16::DI};
        constexpr std::array<std::uint16_t, 8> values{0x1234, 0x5678, 0x9ABC, 0xDEF0, 0xABCD, 0xFEED, 0xBEEF, 0xCAFE};
        for (std::size_t i = 0; i < words.size(); ++i) {
            cpu.registers().write(words[i], values[i]);
        }
        cpu.registers().write(SegmentRegister::ES, 0x2345);
        cpu.registers().write(SegmentRegister::SS, 0x3456);
        cpu.registers().write(SegmentRegister::DS, 0x4567);
        cpu.flags().write(0x08D5);
        const auto flags = cpu.flags().read();
        const auto before = machine.ram;
        for (bool halted : {false, true}) {
            cpu.set_ip(0);
            cpu.set_halted(halted);
            for (int i = 0; i < 5; ++i) {
                static_cast<void>(fetch_modrm_8086(cpu));
                check(cpu.halted() == halted, "fetch changed halt state");
            }
            check(cpu.ip() == bytes.size() && cpu.flags().read() == flags, "IP or FLAGS after stream decode");
            for (std::size_t i = 0; i < words.size(); ++i) {
                check(cpu.registers().read(words[i]) == values[i], "fetch changed a general register");
            }
            check(cpu.registers().read(SegmentRegister::CS) == 0x1200 && cpu.registers().read(SegmentRegister::ES) == 0x2345
                && cpu.registers().read(SegmentRegister::SS) == 0x3456 && cpu.registers().read(SegmentRegister::DS) == 0x4567,
                "fetch changed a segment register");
            check(machine.ram.size() == before.size(), "RAM size changed");
            for (std::size_t i = 0; i < before.size(); ++i) {
                check(machine.ram.read8(i) == before.read8(i), "fetch changed RAM");
            }
        }
    });
    return suite.result();
}
