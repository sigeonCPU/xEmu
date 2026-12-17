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

    if (opcode >= 0x88 && opcode <= 0x8B) {
        const auto modrm = fetch_modrm_8086(cpu);
        const auto length = static_cast<std::uint8_t>(2 + modrm.decoded.displacement_size());
        const bool direction = (opcode & 2u) != 0;
        const bool reg_mode = modrm.decoded.operand_kind() == ModRMOperandKind::Register;
        if ((opcode & 1u) == 0) {
            const Operand8 reg = static_cast<Register8>(modrm.decoded.reg);
            const Operand8 rm = reg_mode ? Operand8{static_cast<Register8>(modrm.decoded.rm)} : Operand8{Memory8{modrm}};
            return DecodedInstruction{Mov8{direction ? reg : rm, direction ? rm : reg}, length};
        }
        const Operand16 reg = static_cast<Register16>(modrm.decoded.reg);
        const Operand16 rm = reg_mode ? Operand16{static_cast<Register16>(modrm.decoded.rm)} : Operand16{Memory16{modrm}};
        return DecodedInstruction{Mov16{direction ? reg : rm, direction ? rm : reg}, length};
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
