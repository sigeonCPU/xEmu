#pragma once
#include <array>
#include <cstdint>

namespace xemu {
enum class Register16 : std::uint8_t {
    AX = 0, CX = 1, DX = 2, BX = 3, SP = 4, BP = 5, SI = 6, DI = 7
};

enum class Register8 : std::uint8_t {
    AL = 0, CL = 1, DL = 2, BL = 3, AH = 4, CH = 5, DH = 6, BH = 7
};

enum class SegmentRegister : std::uint8_t {
    ES = 0, CS = 1, SS = 2, DS = 3
};

class Registers8086 {
public:
    // Invalid register identifiers throw std::out_of_range.
    [[nodiscard]] std::uint16_t read(Register16 reg) const;
    [[nodiscard]] std::uint8_t read(Register8 reg) const;
    [[nodiscard]] std::uint16_t read(SegmentRegister reg) const;
    void write(Register16 reg, std::uint16_t value);
    void write(Register8 reg, std::uint8_t value);
    void write(SegmentRegister reg, std::uint16_t value);

private:
    std::array<std::uint16_t, 8> general_{};
    std::array<std::uint16_t, 4> segments_{};
};
}
