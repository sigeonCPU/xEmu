#include "cpu_test_suite.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/cpu/decoder.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {
using namespace xemu;
using xemu::test::check;

constexpr std::uint16_t code_segment = 0x1200;
constexpr std::uint16_t initial_es = 0x789A;
constexpr std::uint32_t program_address = 0x12000;
constexpr std::array word_registers{
    Register16::AX, Register16::CX, Register16::DX, Register16::BX,
    Register16::SP, Register16::BP, Register16::SI, Register16::DI
};
constexpr std::array byte_registers{
    Register8::AL, Register8::CL, Register8::DL, Register8::BL,
    Register8::AH, Register8::CH, Register8::DH, Register8::BH
};
constexpr std::array<std::uint16_t, 8> initial_words{
    0x1234, 0x5678, 0x9ABC, 0xDEF0, 0x1357, 0x2468, 0xACE1, 0xBDF2
};

struct Machine {
    Ram ram;
    MemoryBus bus{ram};
    Cpu8086 cpu{bus};

    Machine() {
        for (std::size_t index = 0; index < word_registers.size(); ++index) {
            cpu.registers().write(word_registers[index], initial_words[index]);
        }
        cpu.registers().write(SegmentRegister::CS, code_segment);
        cpu.registers().write(SegmentRegister::ES, initial_es);
        cpu.registers().write(SegmentRegister::SS, 0x2345);
        cpu.registers().write(SegmentRegister::DS, 0x6789);
        cpu.flags().write(0x0AD5);
        ram.write8(0, 0xA5);
        ram.write8(ram.size() - 1, 0x5A);
    }

    void load(std::span<const std::uint8_t> program) {
        ram.load(program_address, program);
    }
};

void check_registers(const Cpu8086& cpu, const std::array<std::uint16_t, 8>& expected = initial_words,
    std::uint16_t expected_es = initial_es) {
    const auto& regs = cpu.registers();
    for (std::size_t index = 0; index < word_registers.size(); ++index) {
        check(regs.read(word_registers[index]) == expected[index], "unexpected general register");
    }
    check(regs.read(SegmentRegister::CS) == code_segment, "CS changed");
    check(regs.read(SegmentRegister::ES) == expected_es, "unexpected ES");
    check(regs.read(SegmentRegister::SS) == 0x2345, "SS changed");
    check(regs.read(SegmentRegister::DS) == 0x6789, "DS changed");
    check(cpu.flags().read() == 0xFAD7, "FLAGS changed");
}

void check_ram(const Ram& ram, const Ram& before) {
    check(ram.size() == before.size(), "RAM size changed");
    for (std::size_t address = 0; address < ram.size(); ++address) {
        check(ram.read8(address) == before.read8(address), "RAM changed");
    }
}

void check_start(const StepResult& step, std::uint16_t cs, std::uint16_t ip, std::uint32_t address) {
    check(step.cs == cs && step.ip == ip, "incorrect starting CS:IP");
    check(step.physical_address == address, "incorrect starting physical address");
}
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("B0-B7 decode and write all eight byte registers", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 16> program{
            0xB0, 0x00, 0xB1, 0xFF, 0xB2, 0x71, 0xB3, 0x02,
            0xB4, 0xFF, 0xB5, 0x00, 0xB6, 0xFE, 0xB7, 0x7D
        };
        constexpr std::array<std::uint16_t, 8> expected_words{
            0x1200, 0x56FF, 0x9A71, 0xDE02, 0xFF00, 0x00FF, 0xFE71, 0x7D02
        };
        machine.load(program);
        const auto before = machine.ram;
        auto expected = initial_words;
        for (std::size_t index = 0; index < byte_registers.size(); ++index) {
            const auto ip = static_cast<std::uint16_t>(2 * index);
            const auto step = machine.cpu.step();
            check(step.status == StepStatus::Executed && step.executed(), "byte MOV status");
            check(step.opcode == program[ip] && step.length() == 2, "byte MOV opcode or length");
            check_start(step, code_segment, ip, program_address + ip);
            check(machine.cpu.ip() == ip + 2 && !machine.cpu.halted(), "byte MOV IP or halted");
            const auto& decoded = std::get<MovReg8Immediate>(step.instruction.value().operation);
            check(decoded.destination == byte_registers[index], "byte MOV destination");
            check(decoded.immediate == program[ip + 1], "byte MOV immediate");
            expected[index % 4] = expected_words[index];
            check_registers(machine.cpu, expected);
        }
        check_ram(machine.ram, before);
    });
    suite.scenario("B8-BF decode and write all eight little-endian word registers", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 24> program{
            0xB8, 0x21, 0x43, 0xB9, 0x00, 0x00, 0xBA, 0xFF, 0xFF, 0xBB, 0x78, 0x56,
            0xBC, 0x01, 0x80, 0xBD, 0x80, 0x01, 0xBE, 0xBE, 0xBA, 0xBF, 0xFD, 0xCE
        };
        constexpr std::array<std::uint16_t, 8> expected_words{
            0x4321, 0x0000, 0xFFFF, 0x5678, 0x8001, 0x0180, 0xBABE, 0xCEFD
        };
        machine.load(program);
        const auto before = machine.ram;
        auto expected = initial_words;
        for (std::size_t index = 0; index < word_registers.size(); ++index) {
            const auto ip = static_cast<std::uint16_t>(3 * index);
            const auto step = machine.cpu.step();
            check(step.status == StepStatus::Executed && step.executed(), "word MOV status");
            check(step.opcode == program[ip] && step.length() == 3, "word MOV opcode or length");
            check_start(step, code_segment, ip, program_address + ip);
            check(machine.cpu.ip() == ip + 3 && !machine.cpu.halted(), "word MOV IP or halted");
            const auto& decoded = std::get<MovReg16Immediate>(step.instruction.value().operation);
            check(decoded.destination == word_registers[index], "word MOV destination");
            check(decoded.immediate == expected_words[index], "word MOV immediate");
            expected[index] = expected_words[index];
            check_registers(machine.cpu, expected);
        }
        check_ram(machine.ram, before);
    });
    suite.scenario("decoding consumes only the immediate operand", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 4> program{0xB8, 0xEF, 0xBE, 0x90};
        machine.load(program);
        const auto before = machine.ram;
        const auto opcode = machine.cpu.fetch8();
        const auto decoded = decode_8086(machine.cpu, opcode);
        check(decoded.has_value() && decoded->length == 3, "decoded length");
        const auto& mov = std::get<MovReg16Immediate>(decoded->operation);
        check(mov.destination == Register16::AX && mov.immediate == 0xBEEF, "decoded operands");
        check(machine.cpu.ip() == 3 && !machine.cpu.halted(), "decode-only IP or halted");
        check_registers(machine.cpu);
        check_ram(machine.ram, before);
    });
    suite.scenario("NOP advances one byte and preserves registers, FLAGS and RAM", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 2> program{0x90, 0xF4};
        machine.load(program);
        const auto before = machine.ram;
        const auto step = machine.cpu.step();
        check(step.status == StepStatus::Executed && step.executed(), "NOP status");
        check(step.opcode == 0x90 && step.length() == 1, "NOP opcode or length");
        check(std::holds_alternative<NopInstruction>(step.instruction.value().operation), "decoded NOP");
        check_start(step, code_segment, 0, program_address);
        check(machine.cpu.ip() == 1 && !machine.cpu.halted(), "NOP IP or halted");
        check_registers(machine.cpu);
        check_ram(machine.ram, before);
    });
    suite.scenario("HLT advances IP and preserves other state", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 2> program{0x90, 0xF4};
        machine.load(program);
        machine.cpu.set_ip(1);
        const auto before = machine.ram;
        const auto step = machine.cpu.step();
        check(step.status == StepStatus::HaltInstruction && step.executed(), "HLT status");
        check(step.opcode == 0xF4 && step.length() == 1, "HLT opcode or length");
        check(std::holds_alternative<HltInstruction>(step.instruction.value().operation), "decoded HLT");
        check_start(step, code_segment, 1, program_address + 1);
        check(machine.cpu.ip() == 2 && machine.cpu.halted(), "HLT IP or halted");
        check_registers(machine.cpu);
        check_ram(machine.ram, before);
    });
    suite.scenario("step on an already halted CPU fetches nothing", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 4> program{0xF4, 0xB8, 0xFE, 0xCA};
        machine.load(program);
        check(machine.cpu.step().status == StepStatus::HaltInstruction, "initial HLT");
        const auto before = machine.ram;
        const auto step = machine.cpu.step();
        check(step.status == StepStatus::AlreadyHalted && !step.executed(), "already halted status");
        check(!step.opcode && !step.instruction && step.length() == 0, "unexpected fetch or instruction");
        check_start(step, code_segment, 1, program_address + 1);
        check(machine.cpu.ip() == 1 && machine.cpu.halted(), "already halted IP or halted");
        check_registers(machine.cpu);
        check_ram(machine.ram, before);
    });
    suite.scenario("reset clears HLT and execution resumes at the reset vector", [] {
        Machine machine;
        machine.ram.write8(program_address, 0xF4);
        machine.ram.write8(0xFFFF0, 0x90);
        check(machine.cpu.step().status == StepStatus::HaltInstruction, "initial HLT");
        machine.cpu.reset();
        check(!machine.cpu.halted() && machine.cpu.ip() == 0, "reset halted or IP");
        const auto step = machine.cpu.step();
        check_start(step, 0xFFFF, 0, 0xFFFF0);
        check(step.status == StepStatus::Executed && step.opcode == 0x90, "NOP after reset");
    });
    suite.scenario("unsupported opcode preserves CPU state and RAM", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 5> program{0x90, 0x00, 0xB8, 0xEF, 0xBE};
        machine.load(program);
        machine.cpu.set_ip(1);
        const auto before = machine.ram;
        const auto step = machine.cpu.step();
        check(step.status == StepStatus::UnsupportedOpcode && !step.executed(), "unsupported status");
        check(step.opcode == 0x00 && !step.instruction && step.length() == 0, "unsupported result");
        check_start(step, code_segment, 1, program_address + 1);
        check(machine.cpu.ip() == 1 && !machine.cpu.halted(), "unsupported opcode changed IP or halted");
        check_registers(machine.cpu);
        check_ram(machine.ram, before);
        const auto repeated = machine.cpu.step();
        check(repeated.status == StepStatus::UnsupportedOpcode && repeated.opcode == 0x00, "step skipped unknown opcode");
    });
    suite.scenario("all 256 primary opcodes: 30 supported and 226 diagnostic stops", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        // A MOV AX, F490 followed by HLT also makes an observable trap after
        // every unsupported byte. The first two bytes double as MOV immediates.
        constexpr std::array<std::uint8_t, 4> tail{0xB8, 0x90, 0xF4, 0xF4};
        machine.ram.load(program_address + 2, tail);
        constexpr std::array<std::uint16_t, 8> byte_results{
            0x12B8, 0x56B8, 0x9AB8, 0xDEB8, 0xB834, 0xB878, 0xB8BC, 0xB8F0
        };
        unsigned supported = 0;
        unsigned unsupported = 0;
        for (unsigned opcode = 0; opcode <= 0xFF; ++opcode) {
            cpu.set_ip(1);
            cpu.set_halted(false);
            cpu.registers().write(SegmentRegister::ES, initial_es);
            for (std::size_t i = 0; i < word_registers.size(); ++i) {
                cpu.registers().write(word_registers[i], initial_words[i]);
            }
            const auto byte = static_cast<std::uint8_t>(opcode);
            machine.ram.write8(program_address + 1, byte);
            const bool direct = opcode >= 0xA0 && opcode <= 0xA3;
            const bool group = opcode == 0xC6 || opcode == 0xC7;
            const bool segment = opcode == 0x8C || opcode == 0x8E;
            const bool modrm = group || segment || (opcode >= 0x88 && opcode <= 0x8B);
            machine.ram.write8(program_address + 2, direct ? 0 : (modrm ? 0xC0 : 0xB8));
            machine.ram.write8(program_address + 3, direct ? 0 : 0x90);
            machine.ram.write8(0x67890, 0);
            machine.ram.write8(0x67891, 0);
            const auto before = machine.ram;
            const auto step = cpu.step();
            check_start(step, code_segment, 1, program_address + 1);
            check(step.opcode == byte, "incorrect fetched opcode");
            auto expected = initial_words;
            auto expected_es = initial_es;
            auto expected_ram = before;
            unsigned length = 0;
            if (opcode >= 0x88 && opcode <= 0x8B) {
                length = 2;
            } else if (segment) {
                // C0 is the documented ES/AX register form in both directions.
                length = 2;
                if (opcode == 0x8C) expected[0] = initial_es;
                else expected_es = initial_words[0];
            } else if (direct) {
                length = 3;
                if (opcode == 0xA0) expected[0] = 0x1200;
                if (opcode == 0xA1) expected[0] = 0;
                if (opcode == 0xA2 || opcode == 0xA3) expected_ram.write8(0x67890, 0x34);
                if (opcode == 0xA3) expected_ram.write8(0x67891, 0x12);
            } else if (group) {
                length = opcode == 0xC6 ? 3 : 4;
                expected[0] = opcode == 0xC6 ? 0x1290 : 0xF490;
            } else if (opcode >= 0xB0 && opcode <= 0xB7) {
                const auto i = opcode - 0xB0;
                const auto mov = std::get<MovReg8Immediate>(step.instruction.value().operation);
                check(mov.destination == byte_registers[i] && mov.immediate == 0xB8, "MOV byte operands");
                expected[i % 4] = byte_results[i];
                length = 2;
            } else if (opcode >= 0xB8 && opcode <= 0xBF) {
                const auto i = opcode - 0xB8;
                const auto mov = std::get<MovReg16Immediate>(step.instruction.value().operation);
                check(mov.destination == word_registers[i] && mov.immediate == 0x90B8, "MOV word operands");
                expected[i] = 0x90B8;
                length = 3;
            } else if (opcode == 0x90 || opcode == 0xF4) {
                const auto& op = step.instruction.value().operation;
                check(opcode == 0x90 ? std::holds_alternative<NopInstruction>(op)
                                     : std::holds_alternative<HltInstruction>(op), "NOP or HLT decode");
                length = 1;
            }
            if (length) {
                ++supported;
                check(step.status == (opcode == 0xF4 ? StepStatus::HaltInstruction : StepStatus::Executed),
                    "unexpected execution status");
            } else {
                ++unsupported;
                check(step.status == StepStatus::UnsupportedOpcode && !step.instruction, "expected diagnostic");
                check(cpu.ip() == 1 && !cpu.halted(), "unsupported step changed execution state");
                check_registers(cpu);
                check_ram(machine.ram, before);
                const auto run = cpu.run(3, [](const StepResult&) { check(false, "unexpected trace"); });
                check(run.reason == RunStopReason::UnsupportedOpcode && !run.instructions_executed
                    && run.last_step.value().opcode == byte, "run skipped unsupported byte");
            }
            check(step.executed() == (length != 0) && step.length() == length, "step metadata");
            check(cpu.ip() == 1 + length && cpu.halted() == (opcode == 0xF4), "IP or halted");
            check_registers(cpu, expected, expected_es);
            check_ram(machine.ram, expected_ram);
        }
        check(supported == 30 && unsupported == 226, "primary opcode counts");
    });
    suite.scenario("every supported primary opcode preserves all 512 writable FLAGS patterns", [] {
        // One instruction per primary opcode. The ES load leaves DS and SS intact.
        constexpr std::uint8_t code[]{
            0xB0,1, 0xB1,2, 0xB2,3, 0xB3,4, 0xB4,5, 0xB5,6, 0xB6,7, 0xB7,8,
            0xB8,0x34,0x12, 0xB9,1,0, 0xBA,2,0, 0xBB,0,1,
            0xBC,0,2, 0xBD,0,3, 0xBE,0,4, 0xBF,0,5,
            0x88,0xC4, 0x89,0x07, 0x8A,0xC4, 0x8B,0x6E,0,
            0x8C,0xCA, 0x8E,0xC0, 0xA0,0,1, 0xA1,0,1, 0xA2,2,1, 0xA3,3,1,
            0xC6,0x07,0x55, 0xC7,0x07,0xAA,0xBB, 0x90,0xF4
        };
        constexpr unsigned bits[]{0,2,4,6,7,8,9,10,11};
        for (unsigned pattern = 0; pattern < 512; ++pattern) {
            Machine machine;
            machine.load(code);
            unsigned expected = 0xF002;
            for (unsigned i = 0; i < 9; ++i) expected |= ((pattern >> i) & 1u) << bits[i];
            machine.cpu.flags().write(static_cast<std::uint16_t>(expected));
            const auto result = machine.cpu.run(30, [&](const StepResult&) {
                check(machine.cpu.flags().read() == expected, "instruction changed FLAGS");
            });
            check(result.reason == RunStopReason::HaltInstruction && result.instructions_executed == 30 &&
                machine.cpu.ip() == sizeof(code), "incomplete FLAGS sequence");
        }
    });
    suite.scenario("all 65536 MOV AX immediate values in bounded MOV/NOP/HLT sequences", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 5> program{0xB8, 0, 0, 0x90, 0xF4};
        machine.load(program);
        auto expected = initial_words;
        for (unsigned value = 0; value < 65536; ++value) {
            machine.ram.write8(program_address + 1, static_cast<std::uint8_t>(value % 256));
            machine.ram.write8(program_address + 2, static_cast<std::uint8_t>(value / 256));
            machine.cpu.set_ip(0);
            machine.cpu.set_halted(false);
            const auto run = machine.cpu.run(3);
            check(run.reason == RunStopReason::HaltInstruction && run.instructions_executed == 3
                && machine.cpu.halted() && machine.cpu.ip() == 5, "exact limit HLT");
            expected[0] = static_cast<std::uint16_t>(value);
            check_registers(machine.cpu, expected);
        }
    });
    suite.scenario("NOP opcode at CS:FFFF wraps IP", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFF);
        machine.ram.write8(0x21FFF, 0x90);
        const auto step = machine.cpu.step();
        check_start(step, code_segment, 0xFFFF, 0x21FFF);
        check(step.status == StepStatus::Executed && step.opcode == 0x90, "boundary NOP");
        check(machine.cpu.ip() == 0, "NOP failed to wrap IP");
    });
    suite.scenario("unsupported opcode at CS:FFFF restores the original IP", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFF);
        machine.ram.write8(0x21FFF, 0xEB);
        const auto step = machine.cpu.step();
        check_start(step, code_segment, 0xFFFF, 0x21FFF);
        check(step.status == StepStatus::UnsupportedOpcode && step.opcode == 0xEB, "boundary unsupported status");
        check(machine.cpu.ip() == 0xFFFF && !machine.cpu.halted(), "IP rollback after wrapping");
    });
    suite.scenario("byte immediate is fetched from CS:0000 after IP wraps", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFF);
        machine.ram.write8(0x21FFF, 0xB4);
        machine.ram.write8(0x12000, 0xAB);
        machine.ram.write8(0x22000, 0x99);
        const auto step = machine.cpu.step();
        check_start(step, code_segment, 0xFFFF, 0x21FFF);
        check(step.opcode == 0xB4 && step.length() == 2, "boundary byte MOV");
        check(machine.cpu.registers().read(Register16::AX) == 0xAB34, "wrapped byte immediate");
        check(machine.cpu.ip() == 1, "IP after wrapped byte immediate");
    });
    suite.scenario("word immediate uses CS:FFFF and CS:0000 across IP wrap", [] {
        Machine machine;
        machine.cpu.set_ip(0xFFFE);
        machine.ram.write8(0x21FFE, 0xB8);
        machine.ram.write8(0x21FFF, 0x34);
        machine.ram.write8(0x12000, 0xAB);
        machine.ram.write8(0x22000, 0x99);
        const auto step = machine.cpu.step();
        check_start(step, code_segment, 0xFFFE, 0x21FFE);
        check(step.opcode == 0xB8 && step.length() == 3, "boundary word MOV");
        check(machine.cpu.registers().read(Register16::AX) == 0xAB34, "wrapped word immediate");
        check(machine.cpu.ip() == 1, "IP after wrapped word immediate");
    });
    suite.scenario("word immediate crosses the physical address boundary", [] {
        Machine machine;
        machine.cpu.registers().write(SegmentRegister::CS, 0xFFFF);
        machine.cpu.set_ip(0x000E);
        machine.ram.write8(0xFFFFE, 0xB8);
        machine.ram.write8(0xFFFFF, 0x78);
        machine.ram.write8(0, 0x56);
        const auto step = machine.cpu.step();
        check_start(step, 0xFFFF, 0x000E, 0xFFFFE);
        check(step.opcode == 0xB8 && step.length() == 3, "physical boundary word MOV");
        check(machine.cpu.registers().read(Register16::AX) == 0x5678, "physical wrap immediate");
        check(machine.cpu.ip() == 0x0011 && machine.cpu.instruction_address() == 1, "IP after physical wrap");
    });
    suite.scenario("run stops at HLT and counts it without executing following bytes", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 6> program{0xB0, 0xCD, 0x90, 0xF4, 0xB0, 0xFF};
        machine.load(program);
        const auto result = machine.cpu.run(10);
        check(result.reason == RunStopReason::HaltInstruction && result.instructions_executed == 3, "run HLT result");
        check(result.last_step.value().opcode == 0xF4, "run last opcode");
        check(machine.cpu.ip() == 4 && machine.cpu.halted(), "run HLT IP or halted");
        check(machine.cpu.registers().read(Register16::AX) == 0x12CD, "bytes after HLT executed");
    });
    suite.scenario("run respects the limit and resumes from the next instruction", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 3> program{0x90, 0x90, 0xF4};
        machine.load(program);
        const auto limited = machine.cpu.run(2);
        check(limited.reason == RunStopReason::InstructionLimit && limited.instructions_executed == 2, "instruction limit");
        check(limited.last_step.value().ip == 1, "last step at limit");
        check(machine.cpu.ip() == 2 && !machine.cpu.halted(), "ran past the limit");
        const auto resumed = machine.cpu.run(1);
        check(resumed.reason == RunStopReason::HaltInstruction && resumed.instructions_executed == 1, "HLT at exact limit");
        check(machine.cpu.ip() == 3 && machine.cpu.halted(), "resumed HLT");
    });
    suite.scenario("a zero limit performs no step for running or halted CPUs", [] {
        Machine machine;
        machine.ram.write8(program_address, 0xF4);
        for (const auto halted : std::array{false, true}) {
            machine.cpu.set_halted(halted);
            const auto result = machine.cpu.run(0, [](const StepResult&) { check(false, "zero limit called observer"); });
            check(result.reason == RunStopReason::InstructionLimit && result.instructions_executed == 0, "zero limit result");
            check(!result.last_step && machine.cpu.ip() == 0 && machine.cpu.halted() == halted, "zero limit changed state");
        }
    });
    suite.scenario("run on an already halted CPU executes zero instructions", [] {
        Machine machine;
        machine.ram.write8(program_address, 0xF4);
        check(machine.cpu.step().status == StepStatus::HaltInstruction, "initial HLT");
        const auto result = machine.cpu.run(10);
        check(result.reason == RunStopReason::AlreadyHalted && result.instructions_executed == 0, "run already halted result");
        const auto& step = result.last_step.value();
        check(step.status == StepStatus::AlreadyHalted && !step.opcode, "run fetched while halted");
        check(machine.cpu.ip() == 1 && machine.cpu.halted(), "run changed halted CPU");
    });
    suite.scenario("run stops on an unsupported opcode without counting or tracing it", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 6> program{0x90, 0xEB, 0xB8, 0xEF, 0xBE, 0xF4};
        machine.load(program);
        std::size_t observed = 0;
        const auto result = machine.cpu.run(10, [&](const StepResult& step) {
            check(step.opcode == 0x90, "observer received a nonexecuted or subsequent instruction");
            ++observed;
        });
        check(result.reason == RunStopReason::UnsupportedOpcode && result.instructions_executed == 1, "run unsupported result");
        check(observed == 1, "observed count after unsupported opcode");
        const auto& step = result.last_step.value();
        check(step.status == StepStatus::UnsupportedOpcode && step.opcode == 0xEB, "run missing unsupported opcode");
        check_start(step, code_segment, 1, program_address + 1);
        check(machine.cpu.ip() == 1 && !machine.cpu.halted(), "ran past unsupported opcode");
        check_registers(machine.cpu);
    });
    suite.scenario("demo program yields five executed steps and the complete expected CPU state", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.reset();
        constexpr std::array<std::uint8_t, 10> program{
            0xB8, 0x34, 0x12, 0xBB, 0x78, 0x56, 0xB4, 0xAB, 0x90, 0xF4
        };
        machine.ram.load(0x10000, program);
        cpu.registers().write(SegmentRegister::CS, 0x1000);
        std::vector<StepResult> trace;
        const auto result = cpu.run(64, [&](const StepResult& step) { trace.push_back(step); });
        check(result.reason == RunStopReason::HaltInstruction && result.instructions_executed == 5, "demo run result");
        constexpr std::array<std::uint16_t, 5> offsets{0, 3, 6, 8, 9};
        constexpr std::array<std::uint8_t, 5> lengths{3, 3, 2, 1, 1};
        check(trace.size() == offsets.size(), "demo trace count");
        for (std::size_t index = 0; index < offsets.size(); ++index) {
            const auto offset = offsets[index];
            check_start(trace[index], 0x1000, offset, 0x10000u + offset);
            check(trace[index].executed() && trace[index].opcode == program[offset], "demo trace opcode");
            check(trace[index].length() == lengths[index], "demo trace length");
        }
        constexpr std::array<std::uint16_t, 8> expected{0xAB34, 0, 0, 0x5678, 0, 0, 0, 0};
        for (std::size_t index = 0; index < expected.size(); ++index) {
            check(cpu.registers().read(word_registers[index]) == expected[index], "demo general register");
        }
        check(cpu.registers().read(SegmentRegister::CS) == 0x1000, "demo CS");
        for (const auto reg : std::array{SegmentRegister::ES, SegmentRegister::DS, SegmentRegister::SS}) {
            check(cpu.registers().read(reg) == 0, "demo data segment register");
        }
        check(cpu.ip() == 0x000A && cpu.flags().read() == 0xF002 && cpu.halted(), "demo IP, FLAGS or halted");
    });
    suite.scenario("CPU instances can execute independently on a shared bus", [] {
        Machine machine;
        constexpr std::array<std::uint8_t, 3> program{0xB0, 0x55, 0xF4};
        machine.load(program);
        Cpu8086 other(machine.bus);
        other.registers().write(SegmentRegister::CS, code_segment);
        check(machine.cpu.run(4).reason == RunStopReason::HaltInstruction, "first CPU run");
        check(other.ip() == 0 && !other.halted() && other.registers().read(Register16::AX) == 0, "shared execution state");
        check(other.step().status == StepStatus::Executed, "second CPU step");
        check(other.registers().read(Register16::AX) == 0x0055 && other.ip() == 2 && !other.halted(), "second CPU state");
        check(machine.cpu.registers().read(Register16::AX) == 0x1255 && machine.cpu.ip() == 3
            && machine.cpu.halted(), "first CPU state changed");
    });
    return suite.result();
}
