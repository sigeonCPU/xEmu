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
constexpr std::array segment_names{"ES", "CS", "SS", "DS"};

void format_memory(std::ostream& out, const FetchedModRM& m) {
    constexpr std::array forms{"", "BX+SI", "BX+DI", "BP+SI", "BP+DI", "SI", "DI", "BP", "BX", ""};
    out << '[';
    if (m.decoded.displacement_kind == DisplacementKind8086::DirectAddress16) {
        out << "0x" << std::setw(4) << m.raw_displacement;
    } else {
        out << forms.at(static_cast<std::size_t>(m.decoded.address_form));
        if (m.decoded.displacement_kind == DisplacementKind8086::Disp8) {
            const auto d = m.displacement_value();
            out << (d < 0 ? "-0x" : "+0x") << std::setw(2) << (d < 0 ? -d : d);
        } else if (m.decoded.displacement_kind == DisplacementKind8086::Disp16) {
            out << "+0x" << std::setw(4) << m.raw_displacement;
        }
    }
    out << ']';
}
void format_address(std::ostream& out, const MemoryAddress8086& address) {
    if (const auto* modrm = std::get_if<FetchedModRM>(&address)) format_memory(out, *modrm);
    else out << "[0x" << std::setw(4) << std::get<DirectOffset8086>(address).offset << ']';
}
void format_operand(std::ostream& out, const Operand8& op) {
    if (const auto* r = std::get_if<Register8>(&op)) out << byte_names.at(static_cast<std::uint8_t>(*r));
    else if (const auto* memory = std::get_if<Memory8>(&op)) format_address(out, memory->addressing);
    else out << "0x" << std::setw(2) << static_cast<unsigned>(std::get<Immediate8>(op).value);
}
void format_operand(std::ostream& out, const Operand16& op) {
    if (const auto* r = std::get_if<Register16>(&op)) out << word_names.at(static_cast<std::uint8_t>(*r));
    else if (const auto* segment = std::get_if<SegmentRegister>(&op)) out << segment_names.at(static_cast<std::uint8_t>(*segment));
    else if (const auto* memory = std::get_if<Memory16>(&op)) format_address(out, memory->addressing);
    else out << "0x" << std::setw(4) << std::get<Immediate16>(op).value;
}
void print_instruction(std::ostream& out, const StepResult& step) {
    std::ostringstream bytes;
    bytes << std::hex << std::uppercase << std::setfill('0');
    for (std::uint8_t i = 0; i < step.length(); ++i) {
        if (i) bytes << ' ';
        bytes << std::setw(2) << static_cast<unsigned>(step.bytes.at(i));
    }
    std::ostringstream assembly;
    assembly << std::hex << std::uppercase << std::setfill('0');
    const auto& operation = step.instruction.value().operation;
    if (const auto* mov8 = std::get_if<MovReg8Immediate>(&operation)) {
        const auto immediate = static_cast<unsigned>(mov8->immediate);
        assembly << "MOV " << byte_names.at(static_cast<std::uint8_t>(mov8->destination))
            << ", 0x" << std::setw(2) << immediate;
    } else if (const auto* mov16 = std::get_if<MovReg16Immediate>(&operation)) {
        assembly << "MOV " << word_names.at(static_cast<std::uint8_t>(mov16->destination))
            << ", 0x" << std::setw(4) << mov16->immediate;
    } else if (const auto* mov = std::get_if<Mov8>(&operation)) {
        assembly << "MOV "; if (std::holds_alternative<Memory8>(mov->destination) && std::holds_alternative<Immediate8>(mov->source)) assembly << "BYTE "; format_operand(assembly, mov->destination); assembly << ", "; format_operand(assembly, mov->source);
    } else if (const auto* movword = std::get_if<Mov16>(&operation)) {
        assembly << "MOV "; if (std::holds_alternative<Memory16>(movword->destination) && std::holds_alternative<Immediate16>(movword->source)) assembly << "WORD "; format_operand(assembly, movword->destination); assembly << ", "; format_operand(assembly, movword->source);
    } else if (std::holds_alternative<NopInstruction>(operation)) {
        assembly << "NOP";
    } else if (std::holds_alternative<HltInstruction>(operation)) {
        assembly << "HLT";
    }

    std::ostringstream line;
    line << std::hex << std::uppercase << std::setfill('0')
        << '[' << std::setw(4) << step.cs << ':' << std::setw(4) << step.ip << "] "
        << std::setfill(' ') << std::left << std::setw(8) << bytes.str()
        << "  " << assembly.str() << '\n';
    out << line.str();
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
