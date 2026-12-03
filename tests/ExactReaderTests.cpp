#include "../Memory/ExactReader.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

void Require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
int main() {
    using Address=std::uint64_t;
    std::array<unsigned char,0x2020> output{};
    std::vector<std::tuple<Address,std::size_t>> reads;
    int translations=0,virtualReads=0;
    auto virtualRead=[&](Address address,void*,std::size_t size) {
        ++virtualReads; return address==0x10FF0 && size==output.size();
    };
    auto translate=[&](Address address,Address& physical) {
        ++translations;
        // Three consecutive virtual pages deliberately map to scattered PFNs.
        if (address>=0x10000 && address<0x11000) physical=0x90000+(address&0xFFF);
        else if (address>=0x11000 && address<0x12000) physical=0x30000+(address&0xFFF);
        else if (address>=0x12000 && address<0x13000) physical=0xB0000+(address&0xFFF);
        else if (address>=0x13000 && address<0x14000) physical=0x20000+(address&0xFFF);
        else return false;
        return true;
    };
    auto physicalRead=[&](Address address,void* buffer,std::size_t size) {
        reads.emplace_back(address,size);
        std::memset(buffer,static_cast<int>(address>>16),size); return true;
    };
    Require(exact_memory::Read(0x10FF0,output.data(),output.size(),false,virtualRead,translate,physicalRead),"virtual read");
    Require(virtualReads==1 && translations==0 && reads.empty(),"virtual path translated or fragmented");
    Require(exact_memory::Read(0x10FF0,output.data(),output.size(),true,virtualRead,translate,physicalRead),"physical read");
    Require(translations==4 && reads.size()==4 && virtualReads==1,"not independently translated");
    Require(reads==std::vector<std::tuple<Address,std::size_t>>{{0x90FF0,16},{0x30000,4096},{0xB0000,4096},{0x20000,16}},"page boundaries");
    Require(output[0]==9 && output[15]==9 && output[16]==3 && output[4111]==3 &&
        output[4112]==11 && output.back()==2,"cross-page data assembly");
    reads.clear(); translations=0;
    auto missingPage=[&](Address address,Address& physical) { return address<0x11000 && translate(address,physical); };
    Require(!exact_memory::Read(0x10FF0,output.data(),32,true,virtualRead,missingPage,physicalRead),"translation failure published success");
    Require(reads.size()==1,"read continued past translation failure");
    auto shortRead=[](Address,void*,std::size_t) { return false; };
    Require(!exact_memory::Read(0x10FF0,output.data(),32,true,virtualRead,translate,shortRead),"physical short read published success");
    Require(!exact_memory::Read(0x10000,output.data(),32,false,shortRead,translate,physicalRead),"virtual short read published success");
    int calls=0;
    auto neverRead=[&](Address,void*,std::size_t) { ++calls; return true; };
    for (const auto address : {Address(0),Address(0xFFFF),Address(0x800000000000ULL),Address(~0ULL)})
        Require(!exact_memory::Read(address,output.data(),1,false,neverRead,translate,physicalRead),"invalid address");
    Require(!exact_memory::Read(0x7FFFFFFFFFF0ULL,output.data(),32,false,neverRead,translate,physicalRead),"address overflow");
    Require(!exact_memory::Read(0x10000,output.data(),0,false,neverRead,translate,physicalRead),"empty read");
    Require(!exact_memory::Read(0x10000,nullptr,1,false,neverRead,translate,physicalRead),"null output");
    Require(!exact_memory::Read(0x10000,output.data(),std::size_t(0x100000000ULL),false,neverRead,translate,physicalRead),"DWORD truncation");
    Require(calls==0,"invalid range reached backend");
    std::cout<<"PASS: virtual path, noncontiguous 4-page read, data assembly, translation failure, short reads, address/size bounds\n";
}
