#include "../Memory/LocalScatter.hpp"
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>

#define CHECK(value) do {if (!(value)) throw std::runtime_error(#value);} while(false)
int main() {
    try {
        local_scatter::Batch batch;
        std::uint64_t identity=5;
        std::array<unsigned char,8> out{};
        std::size_t got=123;
        CHECK(batch.Prepare(0x20000,32));
        out.fill(0xFF);
        CHECK(!batch.Read(0x20004,out.data(),out.size(),got,identity));
        CHECK(got==0 && out[0]==0);
        const auto complete=[](std::vector<local_scatter::Request>& items) {
            for (auto& item:items) {
                auto* data=static_cast<unsigned char*>(item.buffer);
                for (std::size_t i=0;i<item.size;++i) data[i]=static_cast<unsigned char>((item.address+i)&255);
                item.ok=true;item.bytesRead=item.size;
            }
        };
        batch.Execute(identity,complete,[&]{return identity;});
        CHECK(batch.Read(0x20004,out.data(),out.size(),got,identity));
        CHECK(got==8 && out[0]==4 && out[7]==11);
        CHECK(!batch.Read(0x2001F,out.data(),out.size(),got,identity));
        CHECK(got==0 && out[0]==0);
        CHECK(!batch.Read(0x20004,out.data(),out.size(),got,identity+1));
        CHECK(got==0);
        std::cout<<"PASS prepared ranges, offsets, execution and identity gates\n";

        CHECK(batch.Prepare(0x20004,2));
        batch.Execute(identity,complete,[&]{return identity;});
        CHECK(batch.Read(0x20004,out.data(),out.size(),got,identity));
        CHECK(out[7]==11);
        CHECK(batch.Prepare(0x20000,64));
        batch.Execute(identity,complete,[&]{return identity;});
        CHECK(batch.Read(0x20038,out.data(),out.size(),got,identity));
        CHECK(out[0]==0x38);
        std::cout<<"PASS duplicate expansion and overlapping ranges\n";

        batch.Execute(identity,[](std::vector<local_scatter::Request>& items) {
            for (auto& item:items) {
                std::memset(item.buffer,0xAA,item.size);
                item.ok=true;item.bytesRead=item.size-1;
            }
        },[&]{return identity;});
        out.fill(0xFF);
        CHECK(!batch.Read(0x20000,out.data(),out.size(),got,identity));
        CHECK(got==0 && out[7]==0);
        std::cout<<"PASS short read output discarded\n";

        batch.Execute(identity,[&](std::vector<local_scatter::Request>& items) {
            complete(items);++identity;
        },[&]{return identity;});
        CHECK(!batch.Read(0x20000,out.data(),out.size(),got,identity));
        CHECK(got==0);
        batch.Clear();
        batch.Execute(identity,complete,[&]{return identity;});
        CHECK(!batch.Read(0x20000,out.data(),out.size(),got,identity));
        CHECK(!batch.Prepare(0xFFFF,8));
        CHECK(!batch.Prepare(0x20000,0));
        CHECK(!batch.Prepare(0x7FFFFFFFFFFFULL,2));
        CHECK(!batch.Prepare(0x20000,(std::numeric_limits<std::size_t>::max)()));
        CHECK(!batch.Prepare(0x20000,256u*1024u*1024u+1));
        std::cout<<"PASS session change, clear and range limits\n";
        std::cout<<"PASS: LocalScatter 4 test groups\n";
    } catch(const std::exception& error) {std::cerr<<error.what()<<"\n";return 1;}
}
