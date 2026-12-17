#include "xemu/core.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/addressing.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include "xemu/version.hpp"
#include <bit>
#include <iomanip>
#include <sstream>

namespace xemu {
std::string version_line() {
    return "xEmu v" + std::string(version) + " " + std::string(version_label);
}
std::string banner() {
    Ram ram;
    MemoryBus bus(ram);
    const Cpu8086 cpu(bus);
    const auto& regs = cpu.registers();

    std::ostringstream out;
    out << version_line() << "\nOpen-source x86 PC Emulator\n\n"
        << "Host: Windows x64\nEngine: Interpreter (initial)\n"
        << "Guest CPU: Intel 8086 (partial)\nRAM: " << ram.size() / 1024
        << " KiB\nAddress bus: " << std::bit_width(address_mask_8086)
        << "-bit\nStatus: Binary Execution & Debugger\n\nCPU State:\n"
        << std::hex << std::uppercase << std::setfill('0')
        << "AX=" << std::setw(4) << regs.read(Register16::AX)
        << " BX=" << std::setw(4) << regs.read(Register16::BX)
        << " CX=" << std::setw(4) << regs.read(Register16::CX)
        << " DX=" << std::setw(4) << regs.read(Register16::DX) << '\n'
        << "SP=" << std::setw(4) << regs.read(Register16::SP)
        << " BP=" << std::setw(4) << regs.read(Register16::BP)
        << " SI=" << std::setw(4) << regs.read(Register16::SI)
        << " DI=" << std::setw(4) << regs.read(Register16::DI) << '\n'
        << "CS=" << std::setw(4) << regs.read(SegmentRegister::CS)
        << " DS=" << std::setw(4) << regs.read(SegmentRegister::DS)
        << " SS=" << std::setw(4) << regs.read(SegmentRegister::SS)
        << " ES=" << std::setw(4) << regs.read(SegmentRegister::ES) << '\n'
        << "IP=" << std::setw(4) << cpu.ip()
        << " FLAGS=" << std::setw(4) << cpu.flags().read() << '\n'
        << "Reset vector: 0x" << std::setw(5) << cpu.instruction_address() << '\n'
        << "Halted: " << (cpu.halted() ? "Yes" : "No") << '\n';
    return out.str();
}
std::string help() {
    return "Usage: xEmu [--help | --version | --demo | --run <file> [options] | --debug <file> [options]]\n"
        "  --help     Show this help message\n"
        "  --version  Show version information\n"
        "  --demo     Run the built-in 8086 program\n"
        "  --run <file>   Execute a flat binary\n"
        "  --debug <file> Start interactive debugger\n"
        "  Options: --load-address HEX --cs HEX --ip HEX --max-instructions N [--trace (run only)]\n";
}
}
