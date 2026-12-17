#pragma once
#include <cstdint>

namespace xemu {
class Cpu8086;

enum class ModRMOperandKind : std::uint8_t { Register, Memory };

enum class EffectiveAddressForm8086 : std::uint8_t {
    None, BxSi, BxDi, BpSi, BpDi, Si, Di, Bp, Bx, DirectAddress16
};

enum class DisplacementKind8086 : std::uint8_t { None, Disp8, Disp16, DirectAddress16 };

struct DecodedModRM {
    std::uint8_t mod;
    // The opcode determines how to interpret REG and register-mode R/M.
    std::uint8_t reg;
    std::uint8_t rm;
    EffectiveAddressForm8086 address_form;
    DisplacementKind8086 displacement_kind;

    [[nodiscard]] ModRMOperandKind operand_kind() const noexcept;
    [[nodiscard]] std::uint8_t displacement_size() const noexcept;
};

struct FetchedModRM {
    DecodedModRM decoded;
    std::uint16_t raw_displacement;

    // Disp8 is signed, the two word forms retain all 16 bits, and None yields zero.
    [[nodiscard]] std::int32_t displacement_value() const noexcept;
};

[[nodiscard]] DecodedModRM decode_modrm_8086(std::uint8_t byte) noexcept;

// Fetches the ModR/M byte and its displacement at CS:IP. Only IP advances.
[[nodiscard]] FetchedModRM fetch_modrm_8086(Cpu8086& cpu);
}
