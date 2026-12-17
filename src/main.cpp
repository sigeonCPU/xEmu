#include "xemu/core.hpp"
#include "xemu/loader/binary_loader.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/ram.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/addressing.hpp"
#include <charconv>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <limits>

namespace {
bool number(std::string s, int base, std::size_t max, std::size_t& value) {
    if (base == 16 && s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s.erase(0, 2);
    if (s.empty()) return false;
    unsigned long long n = 0;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), n, base);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size() || n > max) return false;
    value = static_cast<std::size_t>(n); return true;
}
std::string narrow(const wchar_t* s) {
    std::string out;
    while (*s) { if (*s > 127 || *s < 0) return {}; out.push_back(static_cast<char>(*s++)); }
    return out;
}
void regs(const xemu::Cpu8086& cpu) {
    const auto& r = cpu.registers();
    constexpr const char* names[] = {"AX","CX","DX","BX","SP","BP","SI","DI"};
    std::cout << std::hex << std::uppercase << std::setfill('0');
    for (int i=0;i<8;++i) std::cout << names[i] << '=' << std::setw(4) << r.read(static_cast<xemu::Register16>(i)) << (i==7?'\n':' ');
    constexpr const char* seg[] = {"ES","CS","SS","DS"};
    for (int i=0;i<4;++i) std::cout << seg[i] << '=' << std::setw(4) << r.read(static_cast<xemu::SegmentRegister>(i)) << ' ';
    std::cout << "IP=" << std::setw(4) << cpu.ip() << " FLAGS=" << std::setw(4) << cpu.flags().read() << std::dec << '\n';
}
void report(const xemu::RunResult& result) {
    if (result.reason == xemu::RunStopReason::UnsupportedOpcode && result.last_step) {
        const auto& s = *result.last_step;
        std::cout << std::hex << std::uppercase << std::setfill('0') << "Unsupported opcode: " << std::setw(2) << static_cast<unsigned>(*s.opcode)
            << " at " << std::setw(4) << s.cs << ':' << std::setw(4) << s.ip << " physical 0x" << std::setw(5) << s.physical_address << std::dec;
        switch (s.unsupported_encoding) {
        case xemu::UnsupportedEncoding::MovToCs:
            std::cout << " (MOV to CS is unsupported)";
            break;
        case xemu::UnsupportedEncoding::SegmentRegisterCode:
            std::cout << " (segment register REG must be 0 through 3)";
            break;
        case xemu::UnsupportedEncoding::None:
            break;
        }
        std::cout << '\n';
    }
    std::cout << "Stop reason: " << xemu::stop_reason(result.reason) << "\nInstructions executed: " << result.instructions_executed << '\n';
}
void trace(const xemu::StepResult& s) {
    std::ostringstream out; out << std::hex << std::uppercase << std::setfill('0'); xemu::print_instruction(out,s); std::cout << out.str();
}
int debugger(xemu::Cpu8086& cpu, xemu::Ram& ram, const std::vector<std::uint8_t>& image, std::size_t address, std::uint16_t cs, std::uint16_t ip, std::size_t limit) {
    std::size_t total=0; std::string line;
    while (std::cout << "xemu> " && std::getline(std::cin,line)) {
        std::istringstream in(line); std::vector<std::string> a; std::string token; while(in >> token) a.push_back(token);
        if(a.empty()) continue;
        auto bad=[] { std::cout << "Error: invalid command arguments.\n"; };
        const auto& cmd=a[0];
        if(cmd=="quit" && a.size()==1) break;
        if(cmd=="help" && a.size()==1) std::cout << "help | regs | flags | step [N] | run [N] | mem ADDRESS [COUNT] | reset | restart | status | quit\n";
        else if(cmd=="regs" && a.size()==1) regs(cpu);
        else if(cmd=="flags" && a.size()==1) {
            constexpr const char* names[]={"CF","PF","AF","ZF","SF","TF","IF","DF","OF"};
            constexpr xemu::Flag8086 flags[]={xemu::Flag8086::CF,xemu::Flag8086::PF,xemu::Flag8086::AF,xemu::Flag8086::ZF,xemu::Flag8086::SF,xemu::Flag8086::TF,xemu::Flag8086::IF,xemu::Flag8086::DF,xemu::Flag8086::OF};
            for(int i=0;i<9;++i) std::cout << names[i] << '=' << cpu.flags().test(flags[i]) << (i==8?'\n':' ');
        } else if((cmd=="step" || cmd=="run") && a.size()<=2) {
            std::size_t n=cmd=="step"?1:limit;
            if(a.size()==2 && (!number(a[1],10,limit,n) || n==0)) { bad(); continue; }
            const auto result=cpu.run(n,cmd=="step" ? std::function<void(const xemu::StepResult&)>(trace) : std::function<void(const xemu::StepResult&)>{});
            if (result.instructions_executed > std::numeric_limits<std::size_t>::max() - total) {
                std::cerr << "Internal error: session instruction count overflow.\n";
                return 5;
            }
            total+=result.instructions_executed; report(result);
        } else if(cmd=="mem" && (a.size()==2 || a.size()==3)) {
            std::size_t addr=0,count=16;
            if(!number(a[1],16,ram.size()-1,addr) || (a.size()==3 && (!number(a[2],10,256,count) || count==0)) || count>ram.size()-addr) { bad(); continue; }
            std::cout << std::hex << std::uppercase << std::setfill('0') << std::setw(5) << addr << ':';
            for(std::size_t i=0;i<count;++i) std::cout << ' ' << std::setw(2) << static_cast<unsigned>(ram.read8(addr+i));
            std::cout << std::dec << '\n';
        } else if(cmd=="reset" && a.size()==1) { cpu.reset(); std::cout << "CPU reset.\n"; }
        else if(cmd=="restart" && a.size()==1) { cpu.reset(); ram.clear(); ram.load(address,image); cpu.registers().write(xemu::SegmentRegister::CS,cs); cpu.set_ip(ip); total=0; std::cout << "Session restarted.\n"; }
        else if(cmd=="status" && a.size()==1) {
            std::cout << "CPU model: Intel 8086 (partial)\nHalted: " << (cpu.halted()?"Yes":"No") << std::hex << std::uppercase << std::setfill('0')
                << "\nCS:IP: " << std::setw(4) << cpu.registers().read(xemu::SegmentRegister::CS) << ':' << std::setw(4) << cpu.ip()
                << "\nPhysical address: 0x" << std::setw(5) << cpu.instruction_address() << std::dec << "\nSession instructions: " << total << '\n';
        } else if(cmd=="help"||cmd=="regs"||cmd=="flags"||cmd=="step"||cmd=="run"||cmd=="mem"||cmd=="reset"||cmd=="restart"||cmd=="status"||cmd=="quit") bad();
        else std::cout << "Error: unknown command. Use help.\n";
    }
    return 0;
}
}
int wmain(int argc, wchar_t* argv[]) try {
    if(argc==1) { std::cout << xemu::banner(); return 0; }
    const auto mode=narrow(argv[1]);
    if(argc==2 && mode=="--help") { std::cout << xemu::help(); return 0; }
    if(argc==2 && mode=="--version") { std::cout << xemu::version_line() << '\n'; return 0; }
    if(argc==2 && mode=="--demo") return xemu::demo(std::cout);
    if((mode!="--run" && mode!="--debug") || argc<3 || !argv[2][0] || std::wstring_view(argv[2]).starts_with(L"--")) { std::cerr << "Error: invalid arguments. Use --help for usage.\n"; return 1; }
    std::size_t address=0x10000,cs=0x1000,ip=0,limit=100000; bool tracing=false; std::set<std::string> seen;
    for(int i=3;i<argc;++i) {
        const auto opt=narrow(argv[i]);
        if(!seen.insert(opt).second) { std::cerr << "Error: duplicate option.\n"; return 1; }
        if(opt=="--trace" && mode=="--run") { tracing=true; continue; }
        if(i+1>=argc) { std::cerr << "Error: missing option value.\n"; return 1; }
        const auto value=narrow(argv[++i]); bool ok=false;
        if(opt=="--load-address") ok=number(value,16,0xFFFFF,address);
        else if(opt=="--cs") ok=number(value,16,0xFFFF,cs);
        else if(opt=="--ip") ok=number(value,16,0xFFFF,ip);
        else if(opt=="--max-instructions") ok=number(value,10,10000000,limit) && limit>0;
        if(!ok) { std::cerr << "Error: invalid option or value.\n"; return 1; }
    }
    xemu::Ram ram; xemu::MemoryBus bus(ram); xemu::Cpu8086 cpu(bus);
    std::vector<std::uint8_t> image;
    try { image=xemu::load_binary(std::filesystem::path(argv[2]),ram,address); }
    catch(const std::runtime_error& e) { std::cerr << "Error loading binary: " << e.what() << '\n'; return 2; }
    const auto entry=xemu::physical_address_8086(static_cast<std::uint16_t>(cs),static_cast<std::uint16_t>(ip));
    if(entry<address || entry-address>=image.size()) { std::cerr << "Error: entry point is outside loaded binary.\n"; return 1; }
    cpu.registers().write(xemu::SegmentRegister::CS,static_cast<std::uint16_t>(cs)); cpu.set_ip(static_cast<std::uint16_t>(ip));
    if(mode=="--debug") return debugger(cpu,ram,image,address,static_cast<std::uint16_t>(cs),static_cast<std::uint16_t>(ip),limit);
    const auto result=cpu.run(limit,tracing ? std::function<void(const xemu::StepResult&)>(trace) : std::function<void(const xemu::StepResult&)>{});
    report(result); regs(cpu); std::cout << "Halted: " << (cpu.halted()?"Yes":"No") << '\n';
    switch(result.reason) { case xemu::RunStopReason::HaltInstruction: return 0; case xemu::RunStopReason::UnsupportedOpcode: return 3; case xemu::RunStopReason::InstructionLimit: return 4; default: return 5; }
} catch(const std::exception& e) { std::cerr << "Internal error: " << e.what() << '\n'; return 5; }
