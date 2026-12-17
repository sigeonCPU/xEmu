#include "xemu/cpu/effective_address.hpp"
#include "xemu/cpu/modrm.hpp"
#include "xemu/memory/addressing.hpp"
#include <stdexcept>

namespace xemu {
EffectiveAddress8086 calculate_effective_address_8086(const FetchedModRM& operand, const Registers8086& registers) {
    auto sum = operand.displacement_value();
    auto segment_register = SegmentRegister::DS;
    switch (operand.decoded.address_form) {
    case EffectiveAddressForm8086::BxSi:
        sum += registers.read(Register16::BX);
        sum += registers.read(Register16::SI);
        break;
    case EffectiveAddressForm8086::BxDi:
        sum += registers.read(Register16::BX);
        sum += registers.read(Register16::DI);
        break;
    case EffectiveAddressForm8086::BpSi:
        sum += registers.read(Register16::BP);
        sum += registers.read(Register16::SI);
        segment_register = SegmentRegister::SS;
        break;
    case EffectiveAddressForm8086::BpDi:
        sum += registers.read(Register16::BP);
        sum += registers.read(Register16::DI);
        segment_register = SegmentRegister::SS;
        break;
    case EffectiveAddressForm8086::Si:
        sum += registers.read(Register16::SI);
        break;
    case EffectiveAddressForm8086::Di:
        sum += registers.read(Register16::DI);
        break;
    case EffectiveAddressForm8086::Bp:
        sum += registers.read(Register16::BP);
        segment_register = SegmentRegister::SS;
        break;
    case EffectiveAddressForm8086::Bx:
        sum += registers.read(Register16::BX);
        break;
    case EffectiveAddressForm8086::DirectAddress16:
        break;
    case EffectiveAddressForm8086::None:
        throw std::invalid_argument("An 8086 register operand has no effective address");
    default:
        throw std::invalid_argument("Invalid 8086 effective address form");
    }

    // Wrap the effective offset before translating the segment.
    const auto offset = static_cast<std::uint16_t>(sum);
    const auto segment = registers.read(segment_register);
    return {offset, segment_register, segment, physical_address_8086(segment, offset)};
}
}
