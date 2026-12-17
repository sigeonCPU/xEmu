#pragma once
#include <cstdint>

namespace xemu {
inline constexpr std::uint32_t address_mask_8086 = 0xFFFFFu;
[[nodiscard]] constexpr std::uint32_t physical_address_8086(
    std::uint16_t segment, std::uint16_t offset) noexcept {
    return ((static_cast<std::uint32_t>(segment) << 4u) +
        static_cast<std::uint32_t>(offset)) & address_mask_8086;
}
}
