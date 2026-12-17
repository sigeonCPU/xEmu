#pragma once
#include "xemu/cpu/registers.hpp"
#include <cstdint>
#include <variant>

namespace xemu {
struct MovReg8Immediate {
    Register8 destination;
    std::uint8_t immediate;
};

struct MovReg16Immediate {
    Register16 destination;
    std::uint16_t immediate;
};

struct NopInstruction {};
struct HltInstruction {};

using Operation8086 = std::variant<MovReg8Immediate, MovReg16Immediate, NopInstruction, HltInstruction>;

struct DecodedInstruction {
    Operation8086 operation;
    std::uint8_t length;
};
}
