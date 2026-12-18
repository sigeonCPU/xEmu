#include "xemu/cpu/cpu8086.hpp"
#include "xemu/cpu/decoder.hpp"
#include "xemu/cpu/effective_address.hpp"
#include "xemu/memory/addressing.hpp"
#include "xemu/memory/memory_bus.hpp"

namespace xemu {
namespace {
EffectiveAddress8086 resolve_address(const MemoryAddress8086& addressing, const Registers8086& regs) {
    if (const auto* modrm = std::get_if<FetchedModRM>(&addressing))
        return calculate_effective_address_8086(*modrm, regs);
    const auto offset = std::get<DirectOffset8086>(addressing).offset;
    const auto segment = regs.read(SegmentRegister::DS);
    return {offset, SegmentRegister::DS, segment, physical_address_8086(segment, offset)};
}
std::uint8_t read_operand(const Operand8& operand, const Registers8086& regs, MemoryBus& bus) {
    if (const auto* reg = std::get_if<Register8>(&operand)) return regs.read(*reg);
    if (const auto* immediate = std::get_if<Immediate8>(&operand)) return immediate->value;
    const auto address = resolve_address(std::get<Memory8>(operand).addressing, regs);
    return bus.read8(address.physical_address);
}
std::uint16_t read_operand(const Operand16& operand, const Registers8086& regs, MemoryBus& bus) {
    if (const auto* reg = std::get_if<Register16>(&operand)) return regs.read(*reg);
    if (const auto* reg = std::get_if<SegmentRegister>(&operand)) return regs.read(*reg);
    if (const auto* immediate = std::get_if<Immediate16>(&operand)) return immediate->value;
    const auto address = resolve_address(std::get<Memory16>(operand).addressing, regs);
    const auto lo = bus.read8(address.physical_address);
    const auto hi = bus.read8(physical_address_8086(address.segment, static_cast<std::uint16_t>(address.offset + 1u)));
    return static_cast<std::uint16_t>(lo | (hi << 8u));
}
void write_operand(const Operand8& operand, std::uint8_t value, Registers8086& regs, MemoryBus& bus) {
    if (const auto* reg = std::get_if<Register8>(&operand)) { regs.write(*reg, value); return; }
    const auto address = resolve_address(std::get<Memory8>(operand).addressing, regs);
    bus.write8(address.physical_address, value);
}
void write_operand(const Operand16& operand, std::uint16_t value, Registers8086& regs, MemoryBus& bus) {
    if (const auto* reg = std::get_if<Register16>(&operand)) { regs.write(*reg, value); return; }
    if (const auto* reg = std::get_if<SegmentRegister>(&operand)) { regs.write(*reg, value); return; }
    const auto address = resolve_address(std::get<Memory16>(operand).addressing, regs);
    bus.write8(address.physical_address, static_cast<std::uint8_t>(value));
    bus.write8(physical_address_8086(address.segment, static_cast<std::uint16_t>(address.offset + 1u)), static_cast<std::uint8_t>(value >> 8u));
}
}

StepResult Cpu8086::step() {
    StepResult result{
        .status = StepStatus::AlreadyHalted,
        .cs = registers_.read(SegmentRegister::CS),
        .ip = ip_,
        .physical_address = instruction_address()
    };
    if (halted_) {
        return result;
    }

    const auto opcode = fetch8();
    result.opcode = opcode;
    result.instruction = decode_8086(*this, opcode, &result.unsupported_encoding);
    if (!result.instruction) {
        set_ip(result.ip);
        result.status = StepStatus::UnsupportedOpcode;
        return result;
    }

    for (std::uint8_t i = 0; i < result.length(); ++i) {
        result.bytes.at(i) = bus_.read8(physical_address_8086(result.cs, static_cast<std::uint16_t>(result.ip + i)));
    }
    const auto& operation = result.instruction->operation;
    result.status = StepStatus::Executed;
    if (const auto* mov8 = std::get_if<MovReg8Immediate>(&operation)) {
        registers_.write(mov8->destination, mov8->immediate);
    } else if (const auto* mov16 = std::get_if<MovReg16Immediate>(&operation)) {
        registers_.write(mov16->destination, mov16->immediate);
    } else if (const auto* mov = std::get_if<Mov8>(&operation)) {
        const auto value = read_operand(mov->source, registers_, bus_);
        write_operand(mov->destination, value, registers_, bus_);
    } else if (const auto* movword = std::get_if<Mov16>(&operation)) {
        const auto value = read_operand(movword->source, registers_, bus_);
        write_operand(movword->destination, value, registers_, bus_);
    } else if (std::holds_alternative<HltInstruction>(operation)) {
        halted_ = true;
        result.status = StepStatus::HaltInstruction;
    }
    return result;
}

RunResult Cpu8086::run(std::size_t max_instructions, const std::function<void(const StepResult&)>& observer) {
    RunResult result;
    while (result.instructions_executed < max_instructions) {
        result.last_step = step();
        const auto& current = *result.last_step;
        if (current.executed()) {
            ++result.instructions_executed;
            if (observer) {
                observer(current);
            }
        }
        switch (current.status) {
        case StepStatus::Executed:
            break;
        case StepStatus::HaltInstruction:
            result.reason = RunStopReason::HaltInstruction;
            return result;
        case StepStatus::AlreadyHalted:
            result.reason = RunStopReason::AlreadyHalted;
            return result;
        case StepStatus::UnsupportedOpcode:
            result.reason = RunStopReason::UnsupportedOpcode;
            return result;
        }
    }
    return result;
}
}
