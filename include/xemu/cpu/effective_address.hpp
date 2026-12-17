#pragma once
#include "xemu/cpu/registers.hpp"
#include <cstdint>

namespace xemu {
struct FetchedModRM;

struct EffectiveAddress8086 {
    std::uint16_t offset;
    SegmentRegister segment_register;
    std::uint16_t segment;
    std::uint32_t physical_address;
};

// Uses the default segment for the decoded memory operand.
// Throws std::invalid_argument for a register operand.
[[nodiscard]] EffectiveAddress8086 calculate_effective_address_8086(
    const FetchedModRM& operand, const Registers8086& registers);
}
