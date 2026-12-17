#include "xemu/memory/addressing.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
template<class Exception, class F> void throws(F action) {
    try { action(); } catch (const Exception&) { return; }
    throw std::runtime_error("expected exception was not thrown");
}
}
int main() {
    int failed = 0;
    int count = 0;
    auto scenario = [&](std::string_view name, auto test) {
        ++count;
        try { test(); std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& e) { ++failed; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
    };
    xemu::Ram ram;
    xemu::MemoryBus bus(ram);
    scenario("default size", [&] { check(ram.size() == 1048576u, "size"); });
    scenario("zero initialization", [&] { for (std::size_t i = 0; i < ram.size(); ++i) check(ram.read8(i) == 0, "nonzero byte"); });
    scenario("byte read/write and independent addresses", [&] { ram.write8(50, 0x45); ram.write8(51, 0x67); check(ram.read8(50) == 0x45 && ram.read8(51) == 0x67 && ram.read8(52) == 0, "bytes"); });
    scenario("first and last RAM bytes", [&] { ram.write8(0, 0x12); ram.write8(ram.size()-1, 0x34); check(ram.read8(0) == 0x12 && ram.read8(ram.size()-1) == 0x34, "endpoints"); });
    scenario("out of bounds byte accesses", [&] { throws<std::out_of_range>([&] { (void)ram.read8(ram.size()); }); throws<std::out_of_range>([&] { ram.write8(ram.size(), 0); }); });
    scenario("little endian and aligned word", [&] { bus.write16(0x1000, 0x1234); check(ram.read8(0x1000) == 0x34 && ram.read8(0x1001) == 0x12 && bus.read16(0x1000) == 0x1234, "aligned word"); });
    scenario("unaligned word", [&] { bus.write16(0x1003, 0xCAFE); check(bus.read16(0x1003) == 0xCAFE && ram.read8(0x1003) == 0xFE && ram.read8(0x1004) == 0xCA, "unaligned word"); });
    scenario("20 bit address masking", [&] { bus.write8(0x100005, 0x71); check(bus.read8(5) == 0x71 && bus.read8(0x200005) == 0x71, "mask"); });
    scenario("word crosses physical boundary", [&] { bus.write16(0xFFFFF, 0xABCD); check(ram.read8(0xFFFFF) == 0xCD && ram.read8(0) == 0xAB && bus.read16(0xFFFFF) == 0xABCD, "boundary word"); });
    scenario("maximum bus address", [&] { bus.write16((std::numeric_limits<std::uint32_t>::max)(), 0x9182); check(ram.read8(0xFFFFF) == 0x82 && ram.read8(0) == 0x91 && bus.read16((std::numeric_limits<std::uint32_t>::max)()) == 0x9182, "maximum address"); });
    scenario("segment examples", [&] {
        struct Example { std::uint16_t segment; std::uint16_t offset; std::uint32_t physical; };
        constexpr std::array examples{Example{0,0,0}, Example{0,1,1}, Example{0x1000,0,0x10000}, Example{0x1234,0x5678,0x179B8}, Example{0xFFFF,0,0xFFFF0}, Example{0xFFFF,0x000F,0xFFFFF}, Example{0xFFFF,0x0010,0}, Example{0xFFFF,0xFFFF,0x0FFEF}};
        for (const auto& e : examples) check(xemu::physical_address_8086(e.segment,e.offset) == e.physical, "segment translation");
    });
    scenario("segment boundary matrix", [] {
        constexpr std::array<std::uint16_t, 6> offsets{0, 1, 0xF, 0x10, 0xFFFE, 0xFFFF};
        struct Row { std::uint16_t segment; std::array<std::uint32_t, 6> physical; };
        constexpr Row rows[]{
            {0,      {0,       1,       0xF,     0x10,    0xFFFE,  0xFFFF}},
            {1,      {0x10,    0x11,    0x1F,    0x20,    0x1000E, 0x1000F}},
            {0xF000, {0xF0000, 0xF0001, 0xF000F, 0xF0010, 0xFFFFE, 0xFFFFF}},
            {0xF001, {0xF0010, 0xF0011, 0xF001F, 0xF0020, 0xE,     0xF}},
            {0xFFFE, {0xFFFE0, 0xFFFE1, 0xFFFEF, 0xFFFF0, 0xFFDE,  0xFFDF}},
            {0xFFFF, {0xFFFF0, 0xFFFF1, 0xFFFFF, 0,       0xFFEE,  0xFFEF}}
        };
        for (const auto& row : rows) {
            for (std::size_t i = 0; i < offsets.size(); ++i) {
                check(xemu::physical_address_8086(row.segment, offsets[i]) == row.physical[i],
                    "segment boundary translation");
            }
        }
    });
    scenario("clear entire RAM", [&] { ram.clear(); for (std::size_t i = 0; i < ram.size(); ++i) check(ram.read8(i) == 0, "clear"); });
    scenario("load array", [&] { constexpr std::array<std::uint8_t, 3> data{1, 2, 3}; ram.load(100, data); check(ram.read8(100)==1 && ram.read8(101)==2 && ram.read8(102)==3, "load"); });
    scenario("load to last byte", [&] { constexpr std::array<std::uint8_t, 2> data{0xA1,0xB2}; ram.load(ram.size()-2, data); check(ram.read8(ram.size()-2)==0xA1 && ram.read8(ram.size()-1)==0xB2, "last byte load"); });
    scenario("invalid load has no partial write", [&] { constexpr std::array<std::uint8_t, 2> data{3,4}; ram.write8(ram.size()-1, 0x77); throws<std::out_of_range>([&] { ram.load(ram.size()-1, data); }); check(ram.read8(ram.size()-1)==0x77, "partial write"); });
    scenario("empty load boundaries", [&] { const std::span<const std::uint8_t> empty; ram.load(0,empty); ram.load(ram.size(),empty); throws<std::out_of_range>([&] { ram.load(ram.size()+1,empty); }); });
    scenario("extreme direct addresses", [&] { constexpr std::array<std::uint8_t,1> data{9}; const auto max = (std::numeric_limits<std::size_t>::max)(); throws<std::out_of_range>([&] { ram.load(max,data); }); throws<std::out_of_range>([&] { (void)ram.read8(max); }); throws<std::out_of_range>([&] { ram.write8(max,1); }); });
    scenario("independent RAM instances", [&] { xemu::Ram other; ram.write8(42,0xA5); check(other.read8(42)==0, "shared memory"); other.write8(42,0x5A); check(ram.read8(42)==0xA5, "independent write"); });
    scenario("small RAM and bus validation", [&] { xemu::Ram small(2); small.write8(1,7); check(small.size()==2 && small.read8(1)==7, "small RAM"); throws<std::invalid_argument>([&] { xemu::MemoryBus invalid(small); }); });
    scenario("zero sized RAM", [&] { xemu::Ram empty(0); empty.load(0, {}); throws<std::out_of_range>([&] { (void)empty.read8(0); }); });
    std::cout << count-failed << "/" << count << " scenarios passed\n";
    return failed == 0 ? 0 : 1;
}
