#pragma once
#include "xemu/cpu/instruction.hpp"
#include <cstdint>
#include <optional>

namespace xemu {
class Cpu8086;

// The opcode has already been fetched. Encoded operands advance IP through the CPU's fetch API.
[[nodiscard]] std::optional<DecodedInstruction> decode_8086(Cpu8086& cpu, std::uint8_t opcode,
    UnsupportedEncoding* unsupported = nullptr);
}
