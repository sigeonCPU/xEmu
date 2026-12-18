#include "cpu_test_suite.hpp"
#include "xemu/core.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <span>
#include <sstream>

namespace {
using namespace xemu;
using xemu::test::check;

constexpr std::array general_registers{
    Register16::AX, Register16::CX, Register16::DX, Register16::BX,
    Register16::SP, Register16::BP, Register16::SI, Register16::DI
};
constexpr std::array segment_registers{
    SegmentRegister::ES, SegmentRegister::CS, SegmentRegister::SS, SegmentRegister::DS
};
constexpr std::array<std::uint16_t, 8> initial_general{
    0x1234, 0x5678, 0x9ABC, 0x2000, 0x2222, 0x0010, 0x0021, 0xFFE0
};
constexpr std::array<std::uint16_t, 4> initial_segments{0xA5B6, 0x5000, 0x2100, 0x1000};
constexpr std::uint32_t code_address = 0x50000;

struct Machine {
    Ram ram;
    MemoryBus bus{ram};
    Cpu8086 cpu{bus};

    Machine() {
        for (std::size_t i = 0; i < general_registers.size(); ++i) {
            cpu.registers().write(general_registers[i], initial_general[i]);
        }
        for (std::size_t i = 0; i < segment_registers.size(); ++i) {
            cpu.registers().write(segment_registers[i], initial_segments[i]);
        }
        cpu.flags().write(0x0FD5);
        ram.write8(0, 0xA5);
        ram.write8(ram.size() - 1, 0x5A);
    }
};

void check_state(const Cpu8086& cpu, const std::array<std::uint16_t, 8>& general = initial_general,
    const std::array<std::uint16_t, 4>& segments = initial_segments, std::uint16_t flags = 0xFFD7) {
    for (std::size_t i = 0; i < general_registers.size(); ++i) {
        check(cpu.registers().read(general_registers[i]) == general[i], "unexpected GPR");
    }
    for (std::size_t i = 0; i < segment_registers.size(); ++i) {
        check(cpu.registers().read(segment_registers[i]) == segments[i], "unexpected segment register");
    }
    check(cpu.flags().read() == flags && !cpu.halted(), "unexpected FLAGS or halted state");
}

void check_ram(const Ram& actual, const Ram& expected) {
    for (std::size_t i = 0; i < expected.size(); ++i) {
        check(actual.read8(i) == expected.read8(i), "unexpected RAM byte");
    }
}

void check_mov(const StepResult& step, const Cpu8086& cpu, std::span<const std::uint8_t> bytes,
    std::uint16_t start_ip = 0) {
    check(step.status == StepStatus::Executed && step.executed(), "MOV did not execute");
    check(step.cs == 0x5000 && step.ip == start_ip && step.physical_address == code_address + start_ip,
        "incorrect starting address");
    check(step.opcode == bytes.front() && step.length() == bytes.size() &&
        step.unsupported_encoding == UnsupportedEncoding::None, "incorrect MOV metadata");
    check(cpu.ip() == static_cast<std::uint16_t>(start_ip + bytes.size()), "incorrect post-MOV IP");
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        check(step.bytes[i] == bytes[i], "incorrect original instruction bytes");
    }
}

std::string trace(const StepResult& step) {
    std::ostringstream out;
    print_instruction(out, step);
    return out.str();
}
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("8C and 8E execute or reject all 512 ModR/M encodings", [] {
        // Expected offsets for the fixture, before applying any displacement.
        constexpr std::array<unsigned, 8> offsets{0x2021, 0x1FE0, 0x0031, 0xFFF0, 0x0021, 0xFFE0, 0x0010, 0x2000};
        constexpr std::array<unsigned, 8> bases{0x10000, 0x10000, 0x21000, 0x21000, 0x10000, 0x10000, 0x21000, 0x10000};
        constexpr std::array valid_8c{true, true, true, true, false, false, false, false};
        constexpr std::array valid_8e{true, false, true, true, false, false, false, false};
        for (const std::uint8_t opcode : {std::uint8_t{0x8C}, std::uint8_t{0x8E}}) {
            const bool load = opcode == 0x8E;
            unsigned accepted = 0;
            unsigned rejected = 0;
            unsigned register_forms = 0;
            for (unsigned code = 0; code < 256; ++code) {
                Machine machine;
                auto& cpu = machine.cpu;
                const auto mod = code >> 6;
                const auto reg = (code >> 3) & 7u;
                const auto rm = code & 7u;
                const bool direct = mod == 0 && rm == 6;
                const bool is_register = mod == 3;
                const auto length = direct || mod == 2 ? 4u : mod == 1 ? 3u : 2u;
                const bool valid = (load ? valid_8e : valid_8c)[reg];
                std::array<std::uint8_t, 5> program{opcode, static_cast<std::uint8_t>(code), 0x81, 0xFF, 0xF4};
                program[length] = 0xF4;
                machine.ram.load(code_address, program);

                const auto base = direct ? 0x10000u : bases[rm];
                auto offset = offsets[rm];
                if (direct) offset = 0xFF81;
                if (mod == 1) offset = (offset + 0xFF81u) & 0xFFFFu; // disp8 = -127
                if (mod == 2) offset = (offset + 0xFF81u) & 0xFFFFu;
                const auto lo = base + offset;
                const auto hi = base + ((offset + 1u) & 0xFFFFu);
                machine.ram.write8(lo - 1, 0x69);
                machine.ram.write8(lo, 0xE7);
                machine.ram.write8(hi, 0x34);
                machine.ram.write8(hi + 1, 0x7A);

                auto expected_ram = machine.ram;
                auto general = initial_general;
                auto segments = initial_segments;
                try {
                    if (valid) {
                        ++accepted;
                        if (is_register) ++register_forms;
                        if (load) {
                            segments[reg] = is_register ? initial_general[rm] : 0x34E7;
                        } else if (is_register) {
                            general[rm] = initial_segments[reg];
                        } else {
                            expected_ram.write8(lo, static_cast<std::uint8_t>(initial_segments[reg]));
                            expected_ram.write8(hi, static_cast<std::uint8_t>(initial_segments[reg] >> 8));
                        }
                        check_mov(cpu.step(), cpu, std::span{program}.first(length));
                    } else {
                        ++rejected;
                        const auto run = cpu.run(3, [](const StepResult&) { check(false, "unexpected trace"); });
                        check(run.reason == RunStopReason::UnsupportedOpcode && run.instructions_executed == 0,
                            "unsupported MOV counted or run continued");
                        const auto& step = run.last_step.value();
                        const auto reason = reg == 1 ? UnsupportedEncoding::MovToCs : UnsupportedEncoding::SegmentRegisterCode;
                        check(step.status == StepStatus::UnsupportedOpcode && step.unsupported_encoding == reason,
                            "wrong unsupported diagnostic");
                        check(step.opcode == opcode && !step.instruction && !step.executed() && step.length() == 0,
                            "incorrect unsupported MOV metadata");
                        check(step.cs == 0x5000 && step.ip == 0 && step.physical_address == code_address && cpu.ip() == 0,
                            "unsupported MOV changed instruction address");
                    }
                    check_state(cpu, general, segments);
                    check_ram(machine.ram, expected_ram);
                } catch (const std::exception& error) {
                    std::ostringstream message;
                    message << std::hex << "opcode 0x" << static_cast<unsigned>(opcode) << " ModR/M 0x" << code << ": " << error.what();
                    throw std::runtime_error(message.str());
                }
            }
            check(accepted == (load ? 96u : 128u) && rejected == (load ? 160u : 128u), "ModR/M classification counts");
            check(register_forms == (load ? 24u : 32u), "register-to-register counts");
        }
    });
    suite.scenario("MOV DS, [BX] reads through old DS and the next MOV uses new DS", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 4> program{0x8E, 0x1F, 0x8B, 0x07};
        machine.ram.load(code_address, program);
        machine.bus.write16(0x12000, 0x3000);
        machine.bus.write16(0x32000, 0xCAFE);
        const auto before = machine.ram;
        auto segments = initial_segments;
        segments[3] = 0x3000;
        check_mov(machine.cpu.step(), machine.cpu, std::span{program}.first(2));
        check_state(machine.cpu, initial_general, segments);
        check_mov(machine.cpu.step(), machine.cpu, std::span{program}.last(2), 2);
        auto general = initial_general;
        general[0] = 0xCAFE;
        check_state(machine.cpu, general, segments);
        check_ram(machine.ram, before);
    });
    suite.scenario("MOV SS, [BP] reads through old SS and the next MOV uses new SS", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 6> program{0x8E, 0x56, 0x00, 0x8B, 0x46, 0x00};
        machine.ram.load(code_address, program);
        machine.bus.write16(0x21010, 0x4000);
        machine.bus.write16(0x40010, 0xBEEF);
        const auto before = machine.ram;
        auto segments = initial_segments;
        segments[2] = 0x4000;
        check_mov(machine.cpu.step(), machine.cpu, std::span{program}.first(3));
        check_state(machine.cpu, initial_general, segments);
        check_mov(machine.cpu.step(), machine.cpu, std::span{program}.last(3), 3);
        auto general = initial_general;
        general[0] = 0xBEEF;
        check_state(machine.cpu, general, segments);
        check_ram(machine.ram, before);
    });
    suite.scenario("stack primitives push and pop through the new SS", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 2> program{0x8E, 0xD0}; // MOV SS, AX
        machine.ram.load(code_address, program);
        constexpr auto old_stack_address = 0x23220u; // 2100:2220
        machine.bus.write16(old_stack_address, 0x1111);
        constexpr auto new_stack_address = 0x14560u; // 1234:2220
        machine.bus.write16(new_stack_address, 0x2222);
        machine.cpu.push16(0xABCD);
        check(machine.bus.read16(old_stack_address) == 0xABCD && machine.bus.read16(new_stack_address) == 0x2222,
            "initial push did not use old SS");
        check_mov(machine.cpu.step(), machine.cpu, program);
        check(machine.cpu.pop16() == 0x2222 && machine.cpu.registers().read(Register16::SP) == 0x2222,
            "pop did not use new SS or restore SP");
        machine.cpu.push16(0xBEEF);
        check(machine.bus.read16(new_stack_address) == 0xBEEF && machine.bus.read16(old_stack_address) == 0xABCD,
            "push did not use new SS");
        check(machine.cpu.pop16() == 0xBEEF, "new stack round trip");
        auto segments = initial_segments;
        segments[2] = initial_general[0];
        check_state(machine.cpu, initial_general, segments);
    });
    suite.scenario("segment values are full 16-bit words and preserve reset FLAGS", [] {
        for (const std::uint16_t value : std::array<std::uint16_t, 5>{0, 1, 0x7FFF, 0x8000, 0xFFFF}) {
            Machine machine;
            machine.cpu.flags().write(0xF002);
            machine.cpu.registers().write(Register16::AX, value);
            constexpr std::array<std::uint8_t, 4> program{0x8E, 0xD8, 0x8C, 0xDB}; // MOV DS, AX / MOV BX, DS
            machine.ram.load(code_address, program);
            const auto before = machine.ram;
            check_mov(machine.cpu.step(), machine.cpu, std::span{program}.first(2));
            check_mov(machine.cpu.step(), machine.cpu, std::span{program}.last(2), 2);
            auto general = initial_general;
            general[0] = general[3] = value;
            auto segments = initial_segments;
            segments[3] = value;
            check_state(machine.cpu, general, segments, 0xF002);
            check_ram(machine.ram, before);
        }
    });
    suite.scenario("segment MOV words wrap offsets and physical addresses", [] {
        struct Boundary {
            std::uint16_t ds;
            std::array<std::uint8_t, 3> addressing;
            std::uint32_t lo;
            std::uint32_t hi;
        };
        constexpr std::array boundaries{
            Boundary{0x1000, {0x06, 0xFF, 0xFF}, 0x1FFFF, 0x10000}, // direct offset FFFF
            Boundary{0x1000, {0x87, 0xFF, 0xFF}, 0x11FFF, 0x12000}, // BX + FFFF
            Boundary{0x1000, {0x87, 0xFF, 0x7F}, 0x19FFF, 0x1A000}, // BX + 7FFF
            Boundary{0x1000, {0x87, 0x00, 0x80}, 0x1A000, 0x1A001}, // BX + 8000
            Boundary{0xFFFF, {0x06, 0x0F, 0x00}, 0xFFFFF, 0x00000}, // crosses physical boundary
            Boundary{0xFFFF, {0x06, 0x10, 0x00}, 0x00000, 0x00001}  // first byte wraps physically
        };
        for (const auto& [ds, addressing, lo, hi] : boundaries) {
            Machine machine;
            machine.cpu.registers().write(SegmentRegister::DS, ds);
            const auto [modrm, disp_lo, disp_hi] = addressing;
            const std::array<std::uint8_t, 8> program{0x8C, modrm, disp_lo, disp_hi, 0x8E, modrm, disp_lo, disp_hi};
            machine.ram.load(code_address, program);
            auto expected = machine.ram;
            expected.write8(lo, 0xB6);
            expected.write8(hi, 0xA5);
            check_mov(machine.cpu.step(), machine.cpu, std::span{program}.first(4));
            check_ram(machine.ram, expected);
            machine.ram.write8(lo, 0x78);
            machine.ram.write8(hi, 0x56);
            const auto before = machine.ram;
            check_mov(machine.cpu.step(), machine.cpu, std::span{program}.last(4), 4);
            auto segments = initial_segments;
            segments[0] = 0x5678;
            segments[3] = ds;
            check_state(machine.cpu, initial_general, segments);
            check_ram(machine.ram, before);
        }
    });
    suite.scenario("segment MOV fetch wraps for ModR/M and for a split displacement", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFF);
        machine.ram.write8(0x5FFFF, 0x8C);
        machine.ram.write8(0x50000, 0xC8);
        constexpr std::array<std::uint8_t, 2> read_cs{0x8C, 0xC8};
        check_mov(machine.cpu.step(), machine.cpu, read_cs, 0xFFFF);
        check(machine.cpu.registers().read(Register16::AX) == 0x5000, "MOV AX, CS");

        machine.cpu.set_ip(0xFFFD);
        constexpr std::array<std::uint8_t, 4> read_es{0x8E, 0x06, 0x00, 0x20};
        machine.ram.load(0x5FFFD, std::span{read_es}.first(3));
        machine.ram.write8(0x50000, read_es.back());
        machine.bus.write16(0x12000, 0xF012);
        check_mov(machine.cpu.step(), machine.cpu, read_es, 0xFFFD);
        check(machine.cpu.registers().read(SegmentRegister::ES) == 0xF012, "wrapped direct address");
    });
    suite.scenario("raw MOV CS, AX across IP wrap preserves full state and stops before HLT", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFF);
        machine.ram.write8(0x5FFFF, 0x8E);
        machine.ram.write8(0x50000, 0xC8);
        machine.ram.write8(0x50001, 0xF4);
        const auto before = machine.ram;
        const auto run = machine.cpu.run(2);
        check(run.reason == RunStopReason::UnsupportedOpcode && run.instructions_executed == 0 &&
            run.last_step.value().unsupported_encoding == UnsupportedEncoding::MovToCs, "MOV CS diagnostic");
        check(machine.cpu.ip() == 0xFFFF, "wrapped IP was not restored");
        check_state(machine.cpu);
        check_ram(machine.ram, before);
    });
    suite.scenario("segment MOV traces preserve encodings and operand names", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 20> program{
            0x8C, 0xD8, 0x8C, 0xCB, 0x8E, 0xD2, 0x8E, 0x06, 0x00, 0x20,
            0x8E, 0x5F, 0x02, 0x8C, 0x12, 0x8C, 0x0E, 0x00, 0x20, 0xF4
        };
        constexpr std::array expected{
            "[5000:0000] 8C D8     MOV AX, DS\n", "[5000:0002] 8C CB     MOV BX, CS\n",
            "[5000:0004] 8E D2     MOV SS, DX\n", "[5000:0006] 8E 06 00 20  MOV ES, [0x2000]\n",
            "[5000:000A] 8E 5F 02  MOV DS, [BX+0x02]\n", "[5000:000D] 8C 12     MOV [BP+SI], SS\n",
            "[5000:000F] 8C 0E 00 20  MOV [0x2000], CS\n", "[5000:0013] F4        HLT\n"
        };
        machine.ram.load(code_address, program);
        std::size_t index = 0;
        const auto run = machine.cpu.run(expected.size(), [&](const StepResult& step) {
            check(index < expected.size() && trace(step) == expected[index], "segment MOV trace mismatch");
            ++index;
        });
        check(run.reason == RunStopReason::HaltInstruction && run.instructions_executed == expected.size() &&
            index == expected.size(), "MOV/HLT run count");
    });
    suite.scenario("trace rejects lengths beyond the captured byte array", [] {
        Machine machine;
        machine.ram.write8(code_address, 0x90);
        auto step = machine.cpu.step();
        step.instruction->length = 7;
        xemu::test::check_out_of_range([&] { (void)trace(step); });
    });
    suite.scenario("self-modifying segment MOV keeps original trace and subsequent fetch sees the write", [] {
        Machine machine;
        machine.cpu.registers().write(SegmentRegister::DS, 0x5000);
        machine.cpu.registers().write(SegmentRegister::ES, 0xF490);
        constexpr std::array<std::uint8_t, 5> program{0x8C, 0x06, 0x03, 0x00, 0x90};
        machine.ram.load(code_address, program);
        const auto step = machine.cpu.step();
        check_mov(step, machine.cpu, std::span{program}.first(4));
        check(trace(step) == "[5000:0000] 8C 06 03 00  MOV [0x0003], ES\n", "self-modified trace");
        check(machine.ram.read8(0x50003) == 0x90 && machine.cpu.step().status == StepStatus::HaltInstruction,
            "subsequent fetch did not execute the stored HLT");
    });
    return suite.result();
}
