#include "cpu_test_suite.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace {
using xemu::Cpu8086;
using xemu::Flag8086;
using xemu::Register16;
using xemu::SegmentRegister;
using xemu::test::check;

constexpr std::array general_registers{
    Register16::AX, Register16::CX, Register16::DX, Register16::BX,
    Register16::SP, Register16::BP, Register16::SI, Register16::DI
};
constexpr std::array data_segments{SegmentRegister::ES, SegmentRegister::SS, SegmentRegister::DS};

struct Machine {
    xemu::Ram ram;
    xemu::MemoryBus bus{ram};
    Cpu8086 cpu{bus};
};

void check_reset_state(const Cpu8086& cpu) {
    for (const auto reg : general_registers) {
        check(cpu.registers().read(reg) == 0, "reset general register");
    }
    for (const auto reg : data_segments) {
        check(cpu.registers().read(reg) == 0, "reset data segment");
    }
    check(cpu.registers().read(SegmentRegister::CS) == 0xFFFF, "reset CS");
    check(cpu.ip() == 0, "reset IP");
    check(cpu.flags().read() == 0xF002, "reset FLAGS");
    check(!cpu.halted(), "reset halted state");
    check(cpu.instruction_address() == 0xFFFF0, "physical reset vector");
}
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("copied and moved borrowers share RAM but retain independent CPU state", [] {
        static_assert(!std::is_copy_assignable_v<xemu::MemoryBus> && !std::is_move_assignable_v<Cpu8086>);
        Machine machine;
        auto bus = machine.bus;
        auto moved_bus = std::move(bus);
        auto copy = machine.cpu;
        auto moved_cpu = std::move(copy);
        moved_bus.write8(0xFFFF0, 0xF4);
        check(moved_cpu.step().status == xemu::StepStatus::HaltInstruction, "moved CPU lost its binding");
        check_reset_state(machine.cpu);
        check(machine.cpu.fetch8() == 0xF4 && !machine.cpu.halted(), "borrowers lost shared RAM");
        const auto snapshot = machine.ram;
        moved_bus.write8(0xFFFF0, 0x90);
        check(snapshot.read8(0xFFFF0) == 0xF4 && machine.ram.read8(0xFFFF0) == 0x90, "RAM copy aliases");
    });
    suite.scenario("CPU starts in its full reset state", [] {
        const Machine machine;
        check_reset_state(machine.cpu);
    });
    suite.scenario("reset restores all modified CPU state", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        for (const auto reg : general_registers) {
            cpu.registers().write(reg, 0xA5A5);
        }
        for (const auto reg : data_segments) {
            cpu.registers().write(reg, 0x5A5A);
        }
        cpu.registers().write(SegmentRegister::CS, 0);
        cpu.flags().write(0xFFFF);
        cpu.set_ip(0xABCD);
        cpu.set_halted(true);
        check(cpu.halted(), "set halted state");
        cpu.reset();
        check_reset_state(cpu);
    });
    suite.scenario("CPU construction and reset preserve RAM", [] {
        xemu::Ram ram;
        xemu::MemoryBus bus(ram);
        ram.write8(0, 0x42);
        ram.write8(0xFFFF0, 0xA5);
        Cpu8086 cpu(bus);
        check(ram.read8(0) == 0x42 && ram.read8(0xFFFF0) == 0xA5, "construction changed RAM");
        ram.write8(0xFFFF0, 0x5A);
        cpu.reset();
        check(ram.read8(0) == 0x42 && ram.read8(0xFFFF0) == 0x5A, "reset changed RAM");
        check(cpu.fetch8() == 0x5A, "reset vector fetch");
    });
    suite.scenario("CPU instances sharing a bus keep independent state", [] {
        Machine machine;
        Cpu8086 other(machine.bus);
        other.registers().write(Register16::AX, 0xDEAD);
        other.registers().write(SegmentRegister::CS, 0x1111);
        other.flags().set(Flag8086::ZF);
        other.set_ip(0xCAFE);
        other.set_halted(true);
        check_reset_state(machine.cpu);
        machine.cpu.reset();
        check(other.registers().read(Register16::AX) == 0xDEAD, "AX shared by CPUs");
        check(other.registers().read(SegmentRegister::CS) == 0x1111, "CS shared by CPUs");
        check(other.flags().test(Flag8086::ZF), "FLAGS shared by CPUs");
        check(other.ip() == 0xCAFE && other.halted(), "IP or halted shared by CPUs");
    });
    suite.scenario("IP can advance by an arbitrary 16-bit amount", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.set_ip(0xFFFE);
        cpu.advance_ip(5);
        check(cpu.ip() == 3, "multi-byte IP wrap");
        cpu.advance_ip(0);
        check(cpu.ip() == 3, "zero IP advance");
    });
    suite.scenario("fetch8 uses nonzero CS and advances IP", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::CS, 0x1234);
        cpu.set_ip(0x0056);
        machine.ram.write8(0x12396, 0x69);
        check(cpu.instruction_address() == 0x12396, "CS:IP translation");
        check(cpu.fetch8() == 0x69, "byte at CS:IP");
        check(cpu.ip() == 0x0057, "fetch8 IP advance");
    });
    suite.scenario("sequential fetch8 reads consecutive bytes", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        constexpr std::array<std::uint8_t, 3> code{0x31, 0x48, 0x7F};
        machine.ram.load(0xFFFF0, code);
        for (const auto byte : code) {
            check(cpu.fetch8() == byte, "byte order in the instruction stream");
        }
        check(cpu.ip() == 3, "sequential IP advance");
    });
    suite.scenario("fetch16 reads a little-endian word", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.set_ip(1);
        machine.ram.write8(0xFFFF1, 0x34);
        machine.ram.write8(0xFFFF2, 0x12);
        check(cpu.fetch16() == 0x1234, "instruction word byte order");
        check(cpu.ip() == 3, "fetch16 IP advance");
    });
    suite.scenario("fetch8 wraps IP from FFFF to 0000", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::CS, 0x1200);
        cpu.set_ip(0xFFFF);
        machine.ram.write8(0x21FFF, 0x41);
        machine.ram.write8(0x12000, 0x82);
        check(cpu.fetch8() == 0x41 && cpu.ip() == 0, "first byte and wrapped IP");
        check(cpu.fetch8() == 0x82 && cpu.ip() == 1, "byte from wrapped IP");
    });
    suite.scenario("fetch16 translates CS:IP again after IP wraps", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::CS, 0x1200);
        cpu.set_ip(0xFFFF);
        machine.ram.write8(0x21FFF, 0xCD);
        machine.ram.write8(0x22000, 0x99);
        machine.ram.write8(0x12000, 0xAB);
        check(cpu.fetch16() == 0xABCD, "high byte must come from CS:0000");
        check(cpu.ip() == 1, "IP after cross-boundary fetch16");
    });
    suite.scenario("instruction fetch crosses the physical address boundary", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.set_ip(0x000F);
        machine.ram.write8(0xFFFFF, 0x78);
        machine.ram.write8(0, 0x56);
        check(cpu.fetch16() == 0x5678, "fetch after physical wrap");
        check(cpu.ip() == 0x0011 && cpu.instruction_address() == 1, "address after physical wrap");
    });
    suite.scenario("push16 decrements SP and stores a little-endian word via SS", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::SS, 0x2000);
        cpu.registers().write(Register16::SP, 0x0100);
        cpu.push16(0xCAFE);
        check(cpu.registers().read(Register16::SP) == 0x00FE, "SP after push");
        check(machine.ram.read8(0x200FE) == 0xFE, "stack low byte");
        check(machine.ram.read8(0x200FF) == 0xCA, "stack high byte");
        check(machine.ram.read8(0x00FE) == 0, "push ignored SS");
    });
    suite.scenario("pop16 reads the word at SS:SP and increments SP", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::SS, 0x3456);
        cpu.registers().write(Register16::SP, 0x0010);
        machine.ram.write8(0x34570, 0x68);
        machine.ram.write8(0x34571, 0x24);
        check(cpu.pop16() == 0x2468, "popped word");
        check(cpu.registers().read(Register16::SP) == 0x0012, "SP after pop");
        check(machine.ram.read8(0x34570) == 0x68, "pop changed RAM");
    });
    suite.scenario("multiple pushes and pops use LIFO order", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(Register16::SP, 0x0100);
        cpu.push16(0x1234);
        cpu.push16(0x5678);
        cpu.push16(0x9ABC);
        check(cpu.registers().read(Register16::SP) == 0x00FA, "SP after multiple pushes");
        check(cpu.pop16() == 0x9ABC, "last word");
        check(cpu.pop16() == 0x5678, "middle word");
        check(cpu.pop16() == 0x1234, "first word");
        check(cpu.registers().read(Register16::SP) == 0x0100, "restored SP");
    });
    suite.scenario("SP wraps from 0000 to FFFE and back", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.push16(0x7B8C);
        check(cpu.registers().read(Register16::SP) == 0xFFFE, "SP underflow");
        check(machine.ram.read8(0xFFFE) == 0x8C && machine.ram.read8(0xFFFF) == 0x7B, "word at wrapped SP");
        check(cpu.pop16() == 0x7B8C, "pop at wrapped SP");
        check(cpu.registers().read(Register16::SP) == 0, "SP overflow");
    });
    suite.scenario("stack word at odd SP FFFF wraps within SS", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::SS, 0x1234);
        cpu.registers().write(Register16::SP, 1);
        machine.ram.write8(0x22340, 0x98);
        cpu.push16(0x4567);
        check(cpu.registers().read(Register16::SP) == 0xFFFF, "odd SP underflow");
        check(machine.ram.read8(0x2233F) == 0x67 && machine.ram.read8(0x12340) == 0x45, "unaligned word");
        check(machine.ram.read8(0x22340) == 0x98, "write escaped SS");
        check(cpu.pop16() == 0x4567, "unaligned popped word");
        check(cpu.registers().read(Register16::SP) == 1, "odd SP overflow");
    });
    suite.scenario("pop wraps offset even when the low byte is at physical FFFFF", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::SS, 0xF000);
        cpu.registers().write(Register16::SP, 0xFFFF);
        machine.ram.write8(0xFFFFF, 0x34);
        machine.ram.write8(0xF0000, 0x12);
        machine.ram.write8(0, 0xAB);
        check(cpu.pop16() == 0x1234, "pop used physical zero instead of SS:0000");
        check(cpu.registers().read(Register16::SP) == 1, "SP after pop");
    });
    suite.scenario("stack word crosses the physical address boundary", [] {
        Machine machine;
        auto& cpu = machine.cpu;
        cpu.registers().write(SegmentRegister::SS, 0xFFFF);
        cpu.registers().write(Register16::SP, 0x0011);
        cpu.push16(0x89AB);
        check(cpu.registers().read(Register16::SP) == 0x000F, "SP at physical boundary");
        check(machine.ram.read8(0xFFFFF) == 0xAB, "last physical byte");
        check(machine.ram.read8(0) == 0x89, "wrapped physical byte");
        check(cpu.pop16() == 0x89AB, "pop across physical boundary");
        check(cpu.registers().read(Register16::SP) == 0x0011, "SP restored after physical wrap");
    });
    suite.scenario("distinguish segmented words from consecutive physical bytes", [] {
        struct Case {
            std::uint16_t segment, offset, after;
            std::uint32_t low, high, other;
        };
        // Literal physical addresses. At 000F only the bus wraps, so use
        // the segment base as the incorrect alternative for byte two.
        constexpr Case cases[]{
            {0x1000, 0xFFFF, 1, 0x1FFFF, 0x10000, 0x20000},
            {0x0000, 0xFFFF, 1, 0x0FFFF, 0x00000, 0x10000},
            {0xFFFF, 0xFFFF, 1, 0x0FFEF, 0xFFFF0, 0x0FFF0},
            {0xF000, 0xFFFF, 1, 0xFFFFF, 0xF0000, 0x00000},
            {0xFFFF, 0x000F, 0x11, 0xFFFFF, 0x00000, 0xFFFF0}
        };
        for (const auto& row : cases) {
            Machine m;
            auto& cpu = m.cpu;
            auto& regs = cpu.registers();
            cpu.flags().write(0x0FD5);
            regs.write(SegmentRegister::CS, row.segment);
            regs.write(SegmentRegister::SS, row.segment);
            regs.write(SegmentRegister::DS, row.segment);
            m.ram.write8(row.low, 0x34);
            m.ram.write8(row.high, 0x12);
            m.ram.write8(row.other, 0xA5);
            cpu.set_ip(row.offset);
            check(cpu.fetch16() == 0x1234 && cpu.ip() == row.after, "stream address");
            regs.write(Register16::SP, row.offset);
            check(cpu.pop16() == 0x1234 && regs.read(Register16::SP) == row.after, "stack read");

            regs.write(SegmentRegister::CS, 0x5000);
            cpu.set_ip(0);
            const std::array<std::uint8_t, 4> program{0x8B, 0x1F, 0x89, 0x07}; // BX,[BX] then [BX],AX
            m.ram.load(0x50000, program);
            regs.write(Register16::BX, row.offset);
            check(cpu.step().length() == 2 && regs.read(Register16::BX) == 0x1234, "old BX on read");
            regs.write(Register16::BX, row.offset);
            regs.write(Register16::AX, 0xBEEF);
            check(cpu.step().length() == 2 && m.ram.read8(row.low) == 0xEF &&
                m.ram.read8(row.high) == 0xBE && m.ram.read8(row.other) == 0xA5, "MOV store");
            cpu.push16(0x1234);
            check(regs.read(Register16::SP) == row.offset && m.ram.read8(row.low) == 0x34 &&
                m.ram.read8(row.high) == 0x12 && m.ram.read8(row.other) == 0xA5, "stack write");
            check(cpu.flags().read() == 0xFFD7, "boundary access changed FLAGS");
        }
    });
    return suite.result();
}
