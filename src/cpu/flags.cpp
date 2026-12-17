#include "xemu/cpu/flags.hpp"
#include <bit>
#include <stdexcept>

namespace xemu {
namespace {
std::uint16_t checked_mask(Flag8086 flag) {
    const auto mask = static_cast<std::uint16_t>(flag);
    if (!std::has_single_bit(mask) || (mask & Flags8086::writable_mask) == 0) {
        throw std::out_of_range("Invalid 8086 flag");
    }
    return mask;
}
}

std::uint16_t Flags8086::read() const noexcept {
    return value_;
}

void Flags8086::write(std::uint16_t value) noexcept {
    value_ = static_cast<std::uint16_t>((value & writable_mask) | fixed_ones);
}

bool Flags8086::test(Flag8086 flag) const {
    return (value_ & checked_mask(flag)) != 0;
}

void Flags8086::set(Flag8086 flag) {
    value_ |= checked_mask(flag);
}

void Flags8086::clear(Flag8086 flag) {
    value_ &= static_cast<std::uint16_t>(~checked_mask(flag));
}
}
