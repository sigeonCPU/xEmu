#pragma once
#include <cstdint>

namespace xemu {
enum class Flag8086 : std::uint16_t {
    CF = 1u << 0u,
    PF = 1u << 2u,
    AF = 1u << 4u,
    ZF = 1u << 6u,
    SF = 1u << 7u,
    TF = 1u << 8u,
    IF = 1u << 9u,
    DF = 1u << 10u,
    OF = 1u << 11u
};

class Flags8086 {
public:
    static constexpr std::uint16_t writable_mask = 0x0FD5;
    static constexpr std::uint16_t fixed_ones = 0xF002;

    [[nodiscard]] std::uint16_t read() const noexcept;
    void write(std::uint16_t value) noexcept;

    // Single-flag operations throw std::out_of_range for invalid identifiers.
    [[nodiscard]] bool test(Flag8086 flag) const;
    void set(Flag8086 flag);
    void clear(Flag8086 flag);

private:
    std::uint16_t value_ = fixed_ones;
};
}
