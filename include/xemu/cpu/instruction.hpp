#pragma once
#include "xemu/cpu/registers.hpp"
#include "xemu/cpu/modrm.hpp"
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

struct Memory8 { FetchedModRM addressing; };
struct Memory16 { FetchedModRM addressing; };
using Operand8 = std::variant<Register8, Memory8>;
using Operand16 = std::variant<Register16, Memory16>;
struct Mov8 { Operand8 destination; Operand8 source; };
struct Mov16 { Operand16 destination; Operand16 source; };

struct NopInstruction {};
struct HltInstruction {};

using Operation8086 = std::variant<MovReg8Immediate, MovReg16Immediate, Mov8, Mov16, NopInstruction, HltInstruction>;

struct DecodedInstruction {
    Operation8086 operation;
    std::uint8_t length;
};
}
