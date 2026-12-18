#include "cpu_test_suite.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include "xemu/core.hpp"
#include <array>
#include <sstream>
using namespace xemu;
using xemu::test::check;
namespace {
constexpr std::array<std::uint16_t,8> init{0x1234,0x5678,0x9abc,0x0101,0x2222,0x0202,0x0033,0x0045};
std::uint16_t byte_read(const std::array<std::uint16_t,8>& regs, unsigned code) {
    return static_cast<std::uint16_t>((regs[code % 4] >> (code >= 4 ? 8 : 0)) & 255);
}
void byte_write(std::array<std::uint16_t,8>& regs, unsigned code, unsigned value) {
    const unsigned shift = code >= 4 ? 8 : 0;
    regs[code % 4] = static_cast<std::uint16_t>((regs[code % 4] & ~(255u << shift)) | (value << shift));
}
}
int main() {
 xemu::test::Suite suite;
 suite.scenario("execute all 1024 opcode and ModR/M combinations", [] {
  for (unsigned op=0x88; op<=0x8b; ++op) for (unsigned m=0; m<256; ++m) {
   Ram ram; MemoryBus bus(ram); Cpu8086 cpu(bus);
   auto expected=init;
   for (unsigned i=0;i<8;++i) cpu.registers().write(static_cast<Register16>(i),init[i]);
   cpu.registers().write(SegmentRegister::CS,0x5000); cpu.registers().write(SegmentRegister::DS,0x1000); cpu.registers().write(SegmentRegister::SS,0x2000);
   cpu.flags().write(0x0ad5);
   const unsigned mod=m>>6, reg=(m>>3)&7, rm=m&7;
   const unsigned dispbytes = mod==0 && rm==6 ? 2 : mod==1 ? 1 : mod==2 ? 2 : 0;
   const unsigned length=2+dispbytes;
   bus.write8(0x50000,static_cast<std::uint8_t>(op)); bus.write8(0x50001,static_cast<std::uint8_t>(m));
   bus.write8(0x50002,0xf1); bus.write8(0x50003,0xff);
   // Table derived from the 8086 encoding: each entry selects zero, one, or two registers.
   constexpr int components[8][2]={{3,6},{3,7},{5,6},{5,7},{6,-1},{7,-1},{5,-1},{3,-1}};
   unsigned offset=0;
   if (mod==0 && rm==6) offset=0xfff1;
   else if (mod!=3) {
    offset=init[components[rm][0]];
    if (components[rm][1]>=0) offset+=init[components[rm][1]];
    if (mod==1) offset+=static_cast<unsigned>(-15);
    if (mod==2) offset+=0xfff1;
    offset &= 0xffff;
   }
   const unsigned segment=(mod!=3 && !(mod==0 && rm==6) && (rm==2 || rm==3 || rm==6)) ? 0x2000 : 0x1000;
   const unsigned addr=((segment<<4)+offset)&0xfffff;
   const unsigned next=((segment<<4)+((offset+1)&0xffff))&0xfffff;
   if(mod!=3) {bus.write8(addr,0x6d); bus.write8(next,0xa7); bus.write8((addr-1)&0xfffff,0x59);}
   const bool word=(op&1)!=0, direction=(op&2)!=0;
   const unsigned regval=word ? init[reg] : byte_read(init,reg);
   const unsigned rmval=mod==3 ? (word ? init[rm] : byte_read(init,rm)) : (word ? 0xa76d : 0x6d);
   if(direction || mod==3) {
    const unsigned dst=direction ? reg : rm, val=direction ? rmval : regval;
    if(word) expected[dst]=static_cast<std::uint16_t>(val); else byte_write(expected,dst,val);
   }
   auto expected_ram = ram;
   if (mod != 3 && !direction) {
    expected_ram.write8(addr, static_cast<std::uint8_t>(regval));
    if (word) expected_ram.write8(next, static_cast<std::uint8_t>(regval >> 8));
   }
   const auto step=cpu.step();
   const std::array<std::uint8_t,4> encoded{static_cast<std::uint8_t>(op),static_cast<std::uint8_t>(m),0xf1,0xff};
   for(unsigned i=0;i<length;++i) check(step.bytes.at(i)==encoded[i],"captured MOV bytes");
   for (std::size_t i=0; i<ram.size(); ++i) check(ram.read8(i)==expected_ram.read8(i), "unexpected RAM side effect");
   check(step.status==StepStatus::Executed && step.length()==length && step.opcode==op && step.cs==0x5000 && step.ip==0 && step.physical_address==0x50000 && cpu.ip()==length,"step metadata");
   check(cpu.flags().read()==0xfad7 && !cpu.halted(),"flags or halted");
   for(unsigned i=0;i<8;++i) check(cpu.registers().read(static_cast<Register16>(i))==expected[i],"register state");
   check(cpu.registers().read(SegmentRegister::DS)==0x1000 && cpu.registers().read(SegmentRegister::SS)==0x2000 && cpu.registers().read(SegmentRegister::CS)==0x5000 && cpu.registers().read(SegmentRegister::ES)==0,"segment state");
   if(mod!=3) {
    check(bus.read8(addr)==(!direction ? (regval&255) : 0x6d),"memory low");
    check(bus.read8(next)==(!direction && word ? (regval>>8) : 0xa7),"memory high");
    check(bus.read8((addr-1)&0xfffff)==0x59,"neighbor changed");
   }
  }
 });
 suite.scenario("whole RAM and overlapping register preservation", [] {
  for (unsigned op=0x88;op<=0x8b;++op) for (unsigned modrm : {0xc4u,0xc0u,0x07u}) {
   Ram ram; MemoryBus bus(ram); Cpu8086 cpu(bus); cpu.registers().write(SegmentRegister::CS,0x1000); cpu.registers().write(SegmentRegister::DS,0x2000);
   cpu.registers().write(Register16::AX,0x1234); cpu.registers().write(Register16::BX,0x0101); cpu.flags().write(0x0ad5);
   bus.write8(0x10000,static_cast<std::uint8_t>(op)); bus.write8(0x10001,static_cast<std::uint8_t>(modrm)); bus.write8(0x20101,0x78); bus.write8(0x20102,0x56);
   auto expected=ram;
   if(modrm==0x07 && op==0x88) expected.write8(0x20101,0x34);
   if(modrm==0x07 && op==0x89) {expected.write8(0x20101,0x34); expected.write8(0x20102,0x12);}
   check(cpu.step().status==StepStatus::Executed,"MOV execution");
   for(std::size_t i=0;i<ram.size();++i) check(ram.read8(i)==expected.read8(i),"unexpected RAM change");
   check(cpu.flags().read()==0xfad7,"flags changed");
  }
 });
 suite.scenario("segmented word boundary and physical wrap reads and writes", [] {
  for (const auto seg : {0x1000u,0xffffu}) for (const auto op : {0x89u,0x8bu}) {
   Ram ram; MemoryBus bus(ram); Cpu8086 cpu(bus); cpu.registers().write(SegmentRegister::CS,0x3000); cpu.registers().write(SegmentRegister::DS,static_cast<std::uint16_t>(seg));
   const unsigned off=seg==0x1000 ? 0xffff : 0x000f, low=seg==0x1000 ? 0x1ffff : 0xfffff, high=seg==0x1000 ? 0x10000 : 0;
   bus.write8(0x30000,static_cast<std::uint8_t>(op)); bus.write8(0x30001,0x06); bus.write8(0x30002,static_cast<std::uint8_t>(off)); bus.write8(0x30003,static_cast<std::uint8_t>(off>>8));
   cpu.registers().write(Register16::AX,0x1234); bus.write8(low,0xcd); bus.write8(high,0xab);
   check(cpu.step().length()==4,"boundary length");
   if(op==0x89) check(bus.read8(low)==0x34 && bus.read8(high)==0x12,"boundary store");
   else check(cpu.registers().read(Register16::AX)==0xabcd && bus.read8(low)==0xcd && bus.read8(high)==0xab,"boundary load");
  }
 });
 suite.scenario("instruction and displacement wrap across IP", [] {
  Ram ram; MemoryBus bus(ram); Cpu8086 cpu(bus); cpu.registers().write(SegmentRegister::CS,0x1000); cpu.registers().write(SegmentRegister::DS,0x2000); cpu.set_ip(0xffff);
  bus.write8(0x1ffff,0x8b); bus.write8(0x10000,0x06); bus.write8(0x10001,0x34); bus.write8(0x10002,0x12); bus.write8(0x21234,0x78); bus.write8(0x21235,0x56);
  const auto step=cpu.step(); check(step.length()==4 && cpu.ip()==3 && cpu.registers().read(Register16::AX)==0x5678,"wrapped instruction");
  check(step.bytes==std::array<std::uint8_t,6>{0x8b,0x06,0x34,0x12,0,0},"wrapped bytes");
 });
 suite.scenario("self modification preserves trace and changes next fetch", [] {
  Ram ram; MemoryBus bus(ram); Cpu8086 cpu(bus); cpu.registers().write(SegmentRegister::CS,0); cpu.registers().write(SegmentRegister::DS,0); cpu.registers().write(Register8::AL,0xf4);
  bus.write8(0,0x88); bus.write8(1,0x06); bus.write8(2,0); bus.write8(3,0); bus.write8(4,0x90);
  const auto step=cpu.step(); std::ostringstream out; out << std::hex << std::uppercase; print_instruction(out,step);
  check(bus.read8(0)==0xf4 && out.str().find("88 06 00 00")!=std::string::npos && out.str().find("MOV [0x0000], AL")!=std::string::npos,"self trace");
  cpu.set_ip(0x10); bus.write8(0x10,0x88); bus.write8(0x11,0x06); bus.write8(0x12,0x14); bus.write8(0x13,0); bus.write8(0x14,0x90);
  check(cpu.step().status==StepStatus::Executed && cpu.step().status==StepStatus::HaltInstruction,"modified next instruction");
 });
 return suite.result();
}
