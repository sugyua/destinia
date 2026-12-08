#include "../../common/elf_image.h"
#include "destinia_monsters_hook.h"
#include <array>
#include <fstream>
#include <iterator>
#include <iostream>
#include <stdexcept>
#include <memory>
#include <unicorn/arm.h>
namespace {
constexpr uint32_t base=0x10000000, data=0x20000000, stop=0x20001000, entry=base+0x3d78c;
using Bytes=std::array<uint8_t,0x88>;
void ok(uc_err e) { if(e!=UC_ERR_OK) throw std::runtime_error(uc_strerror(e)); }
void put(Bytes &b,size_t off,uint32_t v,size_t n=2) { for(size_t i=0;i<n;++i)b.at(off+i)=static_cast<uint8_t>(v>>(8*i)); }
Bytes run(const destinia::ArmElfImage &image, Bytes in,int action,int dir,bool native) {
    uc_engine *raw=nullptr;
    ok(uc_open(UC_ARCH_ARM,UC_MODE_ARM,&raw));
    std::unique_ptr<uc_engine,decltype(&uc_close)> uc(raw,&uc_close);
    ok(uc_mem_map(raw,base,image.bytes.size(),UC_PROT_ALL));
    ok(uc_mem_write(raw,base,image.bytes.data(),image.bytes.size()));
    ok(uc_mem_map(raw,data,0x4000,UC_PROT_ALL));
    ok(uc_mem_write(raw,data,in.data(),in.size()));
    destinia::NativeMonsters hook(raw);
    if(native) { std::string error; if(!hook.install(base,error))throw std::runtime_error(error); }
    uint32_t r0=data,r1=static_cast<uint32_t>(action),r2=static_cast<uint32_t>(dir),sp=data+0x3ff0,lr=stop|1;
    ok(uc_reg_write(raw,UC_ARM_REG_R0,&r0));ok(uc_reg_write(raw,UC_ARM_REG_R1,&r1));
    ok(uc_reg_write(raw,UC_ARM_REG_R2,&r2));ok(uc_reg_write(raw,UC_ARM_REG_SP,&sp));ok(uc_reg_write(raw,UC_ARM_REG_LR,&lr));
    ok(uc_emu_start(raw,entry|1,stop,1000000,1000));
    uint32_t pc=0;ok(uc_reg_read(raw,UC_ARM_REG_PC,&pc));
    if(pc!=stop || (native && hook.setActionCalls()!=1))throw std::runtime_error("leaf did not complete / hook not called");
    ok(uc_mem_read(raw,data,in.data(),in.size()));return in;
}
}
int main(int argc,char **argv) {
    try {
        if(argc!=2) return 2;
        std::ifstream file(argv[1],std::ios::binary);
        if(!file) return 2;
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
        destinia::ArmElfImage image;image.parse(bytes);
        unsigned cases=0;
        for(int type:{1,5,8,9,99,100,101,199,200,299,506})
          for(int action:{0,1,2,3,4,9,87,88})
            for(int dir:{-1,0,1,2,3}) {
                Bytes in{};in.fill(0x5a);put(in,0x0a,type);put(in,0x3a,2);
                const auto original=run(image,in,action,dir,false);
                const auto native=run(image,in,action,dir,true);
                if(original!=native) {
                    std::cerr<<"Mismatch type="<<type<<" action="<<action<<" dir="<<dir<<"\n";
                    for(size_t i=0;i<in.size();++i)if(original[i]!=native[i])std::cerr<<"offset "<<i<<" original "<<int(original[i])<<" native "<<int(native[i])<<"\n";
                    return 1;
                }
                ++cases;
            }
        std::cout<<"U4 live ARM/native byte parity: "<<cases<<" cases\n";return 0;
    } catch(const std::exception &e) { std::cerr<<e.what()<<"\n";return 1; }
}
