#include "xemu/cpu/decoder.hpp"
#include "xemu/cpu/cpu8086.hpp"

namespace xemu {
std::optional<DecodedInstruction> decode_8086(Cpu8086& cpu, std::uint8_t opcode) {
    const auto register_code = opcode & 0x07u;
    switch (opcode & 0xF8u) {
    case 0xB0:
        return DecodedInstruction{MovReg8Immediate{static_cast<Register8>(register_code), cpu.fetch8()}, 2};
    case 0xB8:
        return DecodedInstruction{MovReg16Immediate{static_cast<Register16>(register_code), cpu.fetch16()}, 3};
    }

    switch (opcode) {
    case 0x90:
        return DecodedInstruction{NopInstruction{}, 1};
    case 0xF4:
        return DecodedInstruction{HltInstruction{}, 1};
    default:
        return std::nullopt;
    }
}
}
