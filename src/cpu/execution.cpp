#include "xemu/cpu/cpu8086.hpp"
#include "xemu/cpu/decoder.hpp"

namespace xemu {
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
    result.instruction = decode_8086(*this, opcode);
    if (!result.instruction) {
        set_ip(result.ip);
        result.status = StepStatus::UnsupportedOpcode;
        return result;
    }

    const auto& operation = result.instruction->operation;
    result.status = StepStatus::Executed;
    if (const auto* mov8 = std::get_if<MovReg8Immediate>(&operation)) {
        registers_.write(mov8->destination, mov8->immediate);
    } else if (const auto* mov16 = std::get_if<MovReg16Immediate>(&operation)) {
        registers_.write(mov16->destination, mov16->immediate);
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
