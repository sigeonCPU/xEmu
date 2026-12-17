#include "xemu/cpu/modrm.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include <array>

namespace xemu {
ModRMOperandKind DecodedModRM::operand_kind() const noexcept {
    return address_form == EffectiveAddressForm8086::None ? ModRMOperandKind::Register : ModRMOperandKind::Memory;
}

std::uint8_t DecodedModRM::displacement_size() const noexcept {
    switch (displacement_kind) {
    case DisplacementKind8086::Disp8:
        return 1;
    case DisplacementKind8086::Disp16:
    case DisplacementKind8086::DirectAddress16:
        return 2;
    case DisplacementKind8086::None:
        return 0;
    }
    return 0;
}

std::int32_t FetchedModRM::displacement_value() const noexcept {
    if (decoded.displacement_kind == DisplacementKind8086::None) {
        return 0;
    }
    const auto value = static_cast<std::int32_t>(raw_displacement);
    if (decoded.displacement_kind == DisplacementKind8086::Disp8 && value >= 0x80) {
        return value - 0x100;
    }
    return value;
}

DecodedModRM decode_modrm_8086(std::uint8_t byte) noexcept {
    using Form = EffectiveAddressForm8086;
    using Disp = DisplacementKind8086;
    constexpr std::array address_forms{
        Form::BxSi, Form::BxDi, Form::BpSi, Form::BpDi, Form::Si, Form::Di, Form::Bp, Form::Bx
    };
    constexpr std::array memory_displacements{Disp::None, Disp::Disp8, Disp::Disp16};

    const auto mod = static_cast<std::uint8_t>((byte >> 6u) & 0x03u);
    const auto reg = static_cast<std::uint8_t>((byte >> 3u) & 0x07u);
    const auto rm = static_cast<std::uint8_t>(byte & 0x07u);
    if (mod == 3) {
        return {mod, reg, rm, Form::None, Disp::None};
    }
    if (mod == 0 && rm == 6) {
        return {mod, reg, rm, Form::DirectAddress16, Disp::DirectAddress16};
    }
    return {mod, reg, rm, address_forms[rm], memory_displacements[mod]};
}

FetchedModRM fetch_modrm_8086(Cpu8086& cpu) {
    const auto decoded = decode_modrm_8086(cpu.fetch8());
    const auto size = decoded.displacement_size();
    if (size == 1) {
        return {decoded, cpu.fetch8()};
    }
    if (size == 2) {
        return {decoded, cpu.fetch16()};
    }
    return {decoded, 0};
}
}
