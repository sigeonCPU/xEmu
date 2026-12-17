#include "cpu_test_suite.hpp"
#include "xemu/cpu/flags.hpp"
#include <array>
#include <cstdint>
#include <initializer_list>

namespace {
using xemu::Flag8086;
using xemu::Flags8086;
using xemu::test::check;
using xemu::test::check_out_of_range;

struct FlagBit {
    Flag8086 flag;
    std::uint16_t mask;
};

constexpr std::array flag_bits{
    FlagBit{Flag8086::CF, 0x0001}, FlagBit{Flag8086::PF, 0x0004},
    FlagBit{Flag8086::AF, 0x0010}, FlagBit{Flag8086::ZF, 0x0040},
    FlagBit{Flag8086::SF, 0x0080}, FlagBit{Flag8086::TF, 0x0100},
    FlagBit{Flag8086::IF, 0x0200}, FlagBit{Flag8086::DF, 0x0400},
    FlagBit{Flag8086::OF, 0x0800}
};
}

int main() {
    xemu::test::Suite suite;
    suite.scenario("all 65536 FLAGS inputs follow the bit layout", [] {
        Flags8086 flags;
        for (unsigned value = 0; value < 65536; ++value) {
            flags.write(static_cast<std::uint16_t>(value));
            const auto result = flags.read();
            for (unsigned bit = 0; bit < 16; ++bit) {
                const bool reserved_one = bit == 1 || bit >= 12;
                const bool reserved_zero = bit == 3 || bit == 5;
                const bool expected = reserved_one || (!reserved_zero && (value & (1u << bit)));
                check(((result & (1u << bit)) != 0) == expected, "FLAGS bit mismatch");
            }
            for (const auto& bit : flag_bits) {
                check(flags.test(bit.flag) == ((value & bit.mask) != 0), "single flag mismatch");
            }
        }
    });
    suite.scenario("initial FLAGS", [] {
        const Flags8086 flags;
        check(flags.read() == 0xF002, "initial FLAGS value");
        for (const auto bit : flag_bits) {
            check(!flags.test(bit.flag), "initially set writable flag");
        }
    });
    suite.scenario("setting each flag independently", [] {
        for (const auto selected : flag_bits) {
            Flags8086 flags;
            flags.set(selected.flag);
            check(flags.read() == (0xF002u | selected.mask), "set flag bit");
            for (const auto bit : flag_bits) {
                check(flags.test(bit.flag) == (bit.flag == selected.flag), "individual flag read");
            }
        }
    });
    suite.scenario("clearing each flag preserves every other flag", [] {
        for (const auto selected : flag_bits) {
            Flags8086 flags;
            flags.write(0xFFFF);
            flags.clear(selected.flag);
            check(flags.read() == (0xFFD7u & ~static_cast<unsigned>(selected.mask)), "clear flag bit");
            for (const auto bit : flag_bits) {
                check(flags.test(bit.flag) == (bit.flag != selected.flag), "unrelated flag changed");
            }
        }
    });
    suite.scenario("setting a flag preserves an existing flag", [] {
        Flags8086 flags;
        flags.set(Flag8086::IF);
        flags.set(Flag8086::CF);
        check(flags.read() == 0xF203, "existing flag changed");
    });
    suite.scenario("zero FLAGS write forces fixed ones", [] {
        Flags8086 flags;
        flags.write(0xFFFF);
        flags.write(0);
        check(flags.read() == 0xF002, "normalized zero FLAGS");
    });
    suite.scenario("all-ones FLAGS write clears reserved zero bits", [] {
        Flags8086 flags;
        flags.write(0xFFFF);
        check(flags.read() == 0xFFD7, "normalized all-ones FLAGS");
    });
    suite.scenario("mixed FLAGS write preserves only writable bits", [] {
        Flags8086 flags;
        flags.write(0x2928);
        check(flags.read() == 0xF902, "normalized mixed FLAGS");
        flags.write(0x0028);
        check(flags.read() == 0xF002, "reserved zero bits were set");
    });
    suite.scenario("invalid single flag identifiers preserve FLAGS", [] {
        Flags8086 flags;
        flags.write(0xFFD7);
        for (const auto mask : {0, 0x0002, 0x0005, 0x0020, 0x8000}) {
            const auto flag = static_cast<Flag8086>(mask);
            check_out_of_range([&] { (void)flags.test(flag); });
            check_out_of_range([&] { flags.set(flag); });
            check_out_of_range([&] { flags.clear(flag); });
        }
        check(flags.read() == 0xFFD7, "invalid flag operation changed FLAGS");
    });
    return suite.result();
}
