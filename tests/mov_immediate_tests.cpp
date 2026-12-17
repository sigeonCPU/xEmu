#include "cpu_test_suite.hpp"
#include "xemu/cpu/cpu8086.hpp"
#include "xemu/core.hpp"
#include "xemu/memory/memory_bus.hpp"
#include "xemu/memory/ram.hpp"
#include <array>
#include <sstream>
using namespace xemu;
using xemu::test::check;
namespace {
constexpr std::array<std::uint16_t, 8> initial{0x1234,0x5678,0x9abc,0x0101,0x2222,0x0202,0x0033,0x0045};
struct Machine {
 Ram ram; MemoryBus bus{ram}; Cpu8086 cpu{bus};
 Machine() {
  for (unsigned i=0;i<8;++i) cpu.registers().write(static_cast<Register16>(i),initial[i]);
  cpu.registers().write(SegmentRegister::CS,0x5000); cpu.registers().write(SegmentRegister::DS,0x1000);
  cpu.registers().write(SegmentRegister::SS,0x2000); cpu.registers().write(SegmentRegister::ES,0x3000);
  cpu.flags().write(0x0ad5);
 }
};
void same_ram(const Ram& a,const Ram& b) {
 for (std::size_t i=0;i<a.size();++i) check(a.read8(i)==b.read8(i),"RAM differs");
}
void check_state(const Machine& m,const std::array<std::uint16_t,8>& words) {
 for(unsigned i=0;i<8;++i) check(m.cpu.registers().read(static_cast<Register16>(i))==words[i],"register differs");
 check(m.cpu.registers().read(SegmentRegister::CS)==0x5000 && m.cpu.registers().read(SegmentRegister::DS)==0x1000 &&
       m.cpu.registers().read(SegmentRegister::SS)==0x2000 && m.cpu.registers().read(SegmentRegister::ES)==0x3000,"segment differs");
 check(m.cpu.flags().read()==0xfad7 && !m.cpu.halted(),"flags or halted changed");
}
std::uint32_t physical(unsigned seg,unsigned off) { return ((seg<<4)+(off&0xffff))&0xfffff; }
}
int main() {
 xemu::test::Suite suite;
 suite.scenario("all 512 immediate group ModRM encodings", [] {
  Machine m; unsigned valid=0, invalid=0;
  for(unsigned op : {0xc6u,0xc7u}) for(unsigned code=0;code<256;++code) {
   for(unsigned i=0;i<8;++i) m.cpu.registers().write(static_cast<Register16>(i),initial[i]);
   m.cpu.set_ip(0); m.cpu.set_halted(false);
   const unsigned mod=code>>6, group=(code>>3)&7, rm=code&7;
   const unsigned disp=mod==0 && rm==6 ? 2 : mod==1 ? 1 : mod==2 ? 2 : 0;
   const unsigned len=2+disp+(op==0xc6 ? 1 : 2);
   const std::array<std::uint8_t,6> data{static_cast<std::uint8_t>(op),static_cast<std::uint8_t>(code),0xf1,0xff,0xab,0xcd};
   for(unsigned i=0;i<data.size();++i) m.bus.write8(0x50000+i,data[i]);
   // Address table is independent of the production decoder and calculator.
   constexpr int index[8][2]={{3,6},{3,7},{5,6},{5,7},{6,-1},{7,-1},{5,-1},{3,-1}};
   unsigned off=0;
   if(mod==0 && rm==6) off=0xfff1;
   else if(mod!=3) {
    off=initial[index[rm][0]];
    if(index[rm][1]>=0) off+=initial[index[rm][1]];
    if(mod==1) off+=static_cast<unsigned>(-15);
    if(mod==2) off+=0xfff1;
    off&=0xffff;
   }
   const unsigned seg=(mod!=3 && !(mod==0 && rm==6) && (rm==2 || rm==3 || rm==6)) ? 0x2000 : 0x1000;
   const auto addr=physical(seg,off), next=physical(seg,off+1);
   auto expected=initial; auto expected_ram=m.ram;
   const unsigned immediate=data[2+disp] | (op==0xc7 ? static_cast<unsigned>(data[3+disp])<<8 : 0);
   if(group==0) {
    ++valid;
    if(mod==3) {
     if(op==0xc7) expected[rm]=static_cast<std::uint16_t>(immediate);
     else { const unsigned shift=rm>=4 ? 8 : 0; const unsigned i=rm%4;
      expected[i]=static_cast<std::uint16_t>((expected[i]&~(0xffu<<shift)) | (immediate<<shift)); }
    } else {
     expected_ram.write8(addr,static_cast<std::uint8_t>(immediate));
     if(op==0xc7) expected_ram.write8(next,static_cast<std::uint8_t>(immediate>>8));
    }
   } else ++invalid;
   const auto step=m.cpu.step();
   check(step.cs==0x5000 && step.ip==0 && step.physical_address==0x50000 && step.opcode==op,"metadata");
   if(group==0) {
    check(step.status==StepStatus::Executed && step.length()==len && m.cpu.ip()==len,"supported status or length");
    for(unsigned i=0;i<len;++i) check(step.bytes[i]==data[i],"instruction bytes");
   } else {
    check(step.status==StepStatus::UnsupportedOpcode && !step.executed() && !step.instruction && m.cpu.ip()==0,"unsupported extension");
    const auto run=m.cpu.run(2); check(run.reason==RunStopReason::UnsupportedOpcode && run.instructions_executed==0,"unsupported run");
   }
   check_state(m,expected); same_ram(m.ram,expected_ram);
  }
  check(valid==64 && invalid==448,"extension counts");
 });
 suite.scenario("moffs all four opcodes offsets and wrap", [] {
  for(unsigned op=0xa0;op<=0xa3;++op) for(unsigned segment : {0x1000u,0xffffu}) for(unsigned offset : {0u,1u,0x000fu,0xffffu}) {
   Machine m; m.cpu.registers().write(SegmentRegister::DS,static_cast<std::uint16_t>(segment));
   const auto addr=physical(segment,offset), next=physical(segment,offset+1);
   m.bus.write8(0x50000,static_cast<std::uint8_t>(op)); m.bus.write8(0x50001,static_cast<std::uint8_t>(offset)); m.bus.write8(0x50002,static_cast<std::uint8_t>(offset>>8));
   m.bus.write8(addr,0x78); m.bus.write8(next,0x56);
   const auto before=m.ram; auto expected=initial; auto wanted=before;
   if(op==0xa0) expected[0]=0x1278; if(op==0xa1) expected[0]=0x5678;
   if(op==0xa2 || op==0xa3) wanted.write8(addr,0x34); if(op==0xa3) wanted.write8(next,0x12);
   const auto step=m.cpu.step(); check(step.length()==3 && step.status==StepStatus::Executed && m.cpu.ip()==3,"moffs length");
   check(m.cpu.registers().read(SegmentRegister::DS)==segment,"moffs DS changed");
   m.cpu.registers().write(SegmentRegister::DS,0x1000); check_state(m,expected); same_ram(m.ram,wanted);
  }
 });
 suite.scenario("immediate zero and maximum register and memory values", [] {
  for(unsigned op : {0xc6u,0xc7u}) for(unsigned value : {0u,0xffffu}) for(unsigned modrm : {0xc0u,0xc4u,0x06u}) {
   Machine m; const unsigned d=modrm==6 ? 2 : 0;
   m.bus.write8(0x50000,static_cast<std::uint8_t>(op)); m.bus.write8(0x50001,static_cast<std::uint8_t>(modrm));
   if(d) {m.bus.write8(0x50002,0xff); m.bus.write8(0x50003,0xff);}
   m.bus.write8(0x50002+d,static_cast<std::uint8_t>(value)); m.bus.write8(0x50003+d,static_cast<std::uint8_t>(value>>8));
   const auto step=m.cpu.step(); check(step.length()==2+d+(op==0xc6?1:2),"immediate length");
   if(modrm==6) { check(m.bus.read8(0x1ffff)==(value&255),"boundary byte"); if(op==0xc7) check(m.bus.read8(0x10000)==(value>>8),"boundary word"); }
   else if(op==0xc7) check(m.cpu.registers().read(static_cast<Register16>(modrm&7))==value,"word register");
   else check(m.cpu.registers().read(static_cast<Register8>(modrm&7))==(value&255),"byte register");
  }
 });
 suite.scenario("moffs and six-byte immediate cross IP boundary", [] {
  for(unsigned op : {0xa1u,0xc7u}) {
   Machine m; const unsigned start = op==0xc7 ? 0xfffd : 0xfffe; m.cpu.set_ip(static_cast<std::uint16_t>(start));
   const std::array<std::uint8_t,6> group{0xc7,0x06,0x00,0x20,0x34,0x12};
   const std::array<std::uint8_t,3> direct{0xa1,0x00,0x20};
   for(unsigned i=0;i<(op==0xc7?6u:3u);++i) m.bus.write8(physical(0x5000,start+i),op==0xc7?group[i]:direct[i]);
   m.bus.write8(0x12000,0x78); m.bus.write8(0x12001,0x56);
   const auto step=m.cpu.step(); check(step.length()==(op==0xc7?6:3) && m.cpu.ip()==(op==0xc7?3:1),"IP wrap");
   if(op==0xc7) {check(step.bytes==group && m.bus.read8(0x12000)==0x34 && m.bus.read8(0x12001)==0x12,"six bytes");
    std::ostringstream out; out<<std::hex<<std::uppercase; print_instruction(out,step); check(out.str().find("C7 06 00 20 34 12")!=std::string::npos && out.str().find("MOV WORD [0x2000], 0x1234")!=std::string::npos,"six byte trace"); }
   else check(m.cpu.registers().read(Register16::AX)==0x5678,"moffs wrapped fetch");
  }
 });
 suite.scenario("group physical wrap, negative displacement and invalid IP wrap", [] {
  for(unsigned displacement : {0u,0x7fffu,0x8000u,0xffffu}) {
   Machine m; const std::array<std::uint8_t,6> bytes{0xc7,0x87,static_cast<std::uint8_t>(displacement),static_cast<std::uint8_t>(displacement>>8),0x34,0x12};
   for(unsigned i=0;i<bytes.size();++i) m.bus.write8(0x50000+i,bytes[i]);
   const auto address=physical(0x1000,0x0101+displacement);
   check(m.cpu.step().length()==6 && m.bus.read8(address)==0x34 && m.bus.read8(physical(0x1000,0x0102+displacement))==0x12,"disp16 boundary");
  }
  {
   Machine m; m.cpu.registers().write(SegmentRegister::DS,0xffff);
   const std::array<std::uint8_t,6> bytes{0xc7,0x06,0x0f,0x00,0xcd,0xab};
   for(unsigned i=0;i<bytes.size();++i) m.bus.write8(0x50000+i,bytes[i]);
   check(m.cpu.step().length()==6 && m.bus.read8(0xfffff)==0xcd && m.bus.read8(0)==0xab,"group physical wrap");
  }
  {
   Machine m; const std::array<std::uint8_t,4> bytes{0xc6,0x47,0xff,0xab};
   for(unsigned i=0;i<bytes.size();++i) m.bus.write8(0x50000+i,bytes[i]);
   const auto step=m.cpu.step(); std::ostringstream out; out<<std::hex<<std::uppercase; print_instruction(out,step);
   check(m.bus.read8(0x10100)==0xab && out.str().find("MOV BYTE [BX-0x01], 0xAB")!=std::string::npos,"negative displacement trace");
  }
  {
   Machine m; m.cpu.set_ip(0xffff); m.bus.write8(0x5ffff,0xc7); m.bus.write8(0x50000,0xc8);
   const auto before=m.ram; const auto step=m.cpu.step();
   check(step.status==StepStatus::UnsupportedOpcode && m.cpu.ip()==0xffff,"invalid group IP wrap");
   check_state(m,initial); same_ram(m.ram,before);
  }
 });
 suite.scenario("immediate stores modify next instruction and preserve own trace", [] {
  Machine m; m.cpu.registers().write(SegmentRegister::DS,0x5000);
  const std::array<std::uint8_t,7> code{0xc7,0x06,0x05,0x00,0x34,0x12,0xf4};
  for(unsigned i=0;i<code.size();++i) m.bus.write8(0x50000+i,code[i]);
  const auto step=m.cpu.step(); check(step.bytes==std::array<std::uint8_t,6>{0xc7,0x06,0x05,0x00,0x34,0x12},"original bytes");
  check(m.bus.read8(0x50005)==0x34 && m.bus.read8(0x50006)==0x12,"immediate fetch before self write");
  std::ostringstream out; out<<std::hex<<std::uppercase; print_instruction(out,step); check(out.str().find("C7 06 05 00 34 12")!=std::string::npos,"self trace");
  m.cpu.set_ip(0x10); const std::array<std::uint8_t,6> next{0xc6,0x06,0x15,0x00,0xf4,0x90};
  for(unsigned i=0;i<next.size();++i) m.bus.write8(0x50010+i,next[i]);
  check(m.cpu.step().status==StepStatus::Executed && m.cpu.step().status==StepStatus::HaltInstruction,"next fetch");
 });
 return suite.result();
}
