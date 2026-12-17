#pragma once
#include "xemu/cpu/flags.hpp"
#include "xemu/cpu/instruction.hpp"
#include "xemu/cpu/registers.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

namespace xemu {
class MemoryBus;

enum class StepStatus { Executed, HaltInstruction, AlreadyHalted, UnsupportedOpcode };

struct StepResult {
    StepStatus status;
    std::uint16_t cs;
    std::uint16_t ip;
    std::uint32_t physical_address;
    std::optional<std::uint8_t> opcode{};
    std::optional<DecodedInstruction> instruction{};
    std::array<std::uint8_t, 6> bytes{};
    UnsupportedEncoding unsupported_encoding = UnsupportedEncoding::None;

    [[nodiscard]] bool executed() const noexcept {
        return status == StepStatus::Executed || status == StepStatus::HaltInstruction;
    }

    [[nodiscard]] std::uint8_t length() const noexcept {
        return instruction ? instruction->length : 0;
    }
};

enum class RunStopReason { InstructionLimit, HaltInstruction, AlreadyHalted, UnsupportedOpcode };

struct RunResult {
    RunStopReason reason = RunStopReason::InstructionLimit;
    std::size_t instructions_executed = 0;
    std::optional<StepResult> last_step{};
};

// The memory bus must outlive the CPU.
class Cpu8086 {
public:
    explicit Cpu8086(MemoryBus& bus) noexcept;
    void reset() noexcept;

    [[nodiscard]] Registers8086& registers() noexcept;
    [[nodiscard]] const Registers8086& registers() const noexcept;
    [[nodiscard]] Flags8086& flags() noexcept;
    [[nodiscard]] const Flags8086& flags() const noexcept;

    [[nodiscard]] std::uint16_t ip() const noexcept;
    void set_ip(std::uint16_t value) noexcept;
    void advance_ip(std::uint16_t amount = 1) noexcept;
    [[nodiscard]] std::uint32_t instruction_address() const noexcept;

    [[nodiscard]] bool halted() const noexcept;
    void set_halted(bool value) noexcept;

    [[nodiscard]] std::uint8_t fetch8();
    [[nodiscard]] std::uint16_t fetch16();
    void push16(std::uint16_t value);
    [[nodiscard]] std::uint16_t pop16();

    [[nodiscard]] StepResult step();
    // The optional observer receives each executed instruction, including HLT.
    [[nodiscard]] RunResult run(std::size_t max_instructions,
        const std::function<void(const StepResult&)>& observer = {});

private:
    MemoryBus& bus_;
    Registers8086 registers_;
    Flags8086 flags_;
    std::uint16_t ip_ = 0;
    bool halted_ = false;
};
}
