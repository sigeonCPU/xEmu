#include "xemu/core.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/addressing.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace xemu {
constexpr std::array byte_names{"AL", "CL", "DL", "BL", "AH", "CH", "DH", "BH"};
constexpr std::array word_names{"AX", "CX", "DX", "BX", "SP", "BP", "SI", "DI"};

void print_instruction(std::ostream& out, const StepResult& step) {
    std::ostringstream bytes;
    bytes << std::hex << std::uppercase << std::setfill('0')
        << std::setw(2) << static_cast<unsigned>(step.opcode.value());
    std::ostringstream assembly;
    assembly << std::hex << std::uppercase << std::setfill('0');
    const auto& operation = step.instruction.value().operation;
    if (const auto* mov8 = std::get_if<MovReg8Immediate>(&operation)) {
        const auto immediate = static_cast<unsigned>(mov8->immediate);
        bytes << ' ' << std::setw(2) << immediate;
        assembly << "MOV " << byte_names.at(static_cast<std::uint8_t>(mov8->destination))
            << ", 0x" << std::setw(2) << immediate;
    } else if (const auto* mov16 = std::get_if<MovReg16Immediate>(&operation)) {
        bytes << ' ' << std::setw(2) << (mov16->immediate & 0xFFu)
            << ' ' << std::setw(2) << (mov16->immediate >> 8u);
        assembly << "MOV " << word_names.at(static_cast<std::uint8_t>(mov16->destination))
            << ", 0x" << std::setw(4) << mov16->immediate;
    } else if (std::holds_alternative<NopInstruction>(operation)) {
        assembly << "NOP";
    } else if (std::holds_alternative<HltInstruction>(operation)) {
        assembly << "HLT";
    }

    out << '[' << std::setw(4) << step.cs << ':' << std::setw(4) << step.ip << "] "
        << std::setfill(' ') << std::left << std::setw(8) << bytes.str()
        << std::right << std::setfill('0') << "  " << assembly.str() << '\n';
}

std::string_view stop_reason(RunStopReason reason) {
    switch (reason) {
    case RunStopReason::HaltInstruction:
        return "HLT";
    case RunStopReason::AlreadyHalted:
        return "Already halted";
    case RunStopReason::UnsupportedOpcode:
        return "Unsupported opcode";
    case RunStopReason::InstructionLimit:
        return "Instruction limit";
    }
    return "Unknown";
}

int demo(std::ostream& output) {
    constexpr std::array<std::uint8_t, 10> program{
        0xB8, 0x34, 0x12, 0xBB, 0x78, 0x56, 0xB4, 0xAB, 0x90, 0xF4
    };
    constexpr std::uint16_t segment = 0x1000;
    constexpr std::uint16_t offset = 0;
    constexpr std::size_t instruction_limit = 64;

    Ram ram;
    MemoryBus bus(ram);
    Cpu8086 cpu(bus);
    ram.load(physical_address_8086(segment, offset), program);
    cpu.registers().write(SegmentRegister::CS, segment);
    cpu.set_ip(offset);

    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    const auto result = cpu.run(instruction_limit, [&](const StepResult& step) {
        print_instruction(out, step);
    });
    const auto& regs = cpu.registers();
    out << "\nExecution result:\n"
        << "AX=" << std::setw(4) << regs.read(Register16::AX)
        << " BX=" << std::setw(4) << regs.read(Register16::BX)
        << " CX=" << std::setw(4) << regs.read(Register16::CX)
        << " DX=" << std::setw(4) << regs.read(Register16::DX) << '\n'
        << "CS=" << std::setw(4) << regs.read(SegmentRegister::CS)
        << " IP=" << std::setw(4) << cpu.ip()
        << " FLAGS=" << std::setw(4) << cpu.flags().read() << '\n'
        << "Instructions executed: " << std::dec << result.instructions_executed << '\n'
        << "Halted: " << (cpu.halted() ? "Yes" : "No") << '\n'
        << "Stop reason: " << stop_reason(result.reason) << '\n';
    output << out.str();
    return result.reason == RunStopReason::HaltInstruction ? 0 : 1;
}
}
