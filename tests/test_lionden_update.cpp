#include "lionden_update.h"
#include <cassert>
#include <cstring>
#include <vector>

int main() {
    using namespace lionden_update;
    uint16_t v=0;
    assert(version("0.4.3",v) && v==67);
    assert(version("63.63.15",v) && v==65535);
    assert(!version("0.4.16",v) && !version("0.64.0",v));
    assert(!version("0.04.3",v) && !version("0.4.3-fix1",v));
    assert(!version("0.4.3.1",v) && !version("0.4.99999999999999999999999",v));
    const std::string hash(64,'a');
    std::string good="LIONDEN_UPDATE_V1\n0.4.3\n000400000F7B1900\n16384\n"+hash+"\n";
    Manifest m;
    assert(parse(good,m) && m.number==67 && m.size==16384 && m.sha256==hash);
    assert(cia_url(m)==std::string(repo)+"download/lionden-v0.4.3/LionDen.cia");
    assert(!parse(good+"extra\n",m));
    assert(!parse(good.substr(0,good.size()-1),m));
    auto invalid=good; invalid[invalid.find(title_id)]='1'; assert(!parse(invalid,m));
    invalid=good; invalid[invalid.find(hash)]='g'; assert(!parse(invalid,m));
    invalid=good; invalid.replace(invalid.find("16384"),5,"268435457"); assert(!parse(invalid,m));
    invalid=good; invalid.replace(invalid.find("16384"),5,"00001"); assert(!parse(invalid,m));
    assert(parse(good,m));
    std::vector<unsigned char> data(m.size);
    auto write=[&](size_t off,uint64_t val,size_t n,bool big=false) {
        for(size_t i=0;i<n;++i) data[off+(big?n-1-i:i)]=static_cast<unsigned char>(val>>(i*8));
    };
    const size_t start=0x2040, tmd=0x200, content=start+tmd, body=start+0x140;
    write(0,0x2020,4); write(16,tmd,4); write(24,data.size()-content,8);
    write(start,0x10004,4,true);
    write(body+76,0x000400000F7B1900ull,8,true);
    write(body+0x9c,m.number,2,true);
    memcpy(data.data()+content+256,"NCCH",4);
    write(content+280,0x000400000F7B1900ull,8);
    auto read=[&](uint64_t off,unsigned char *p,size_t n) {
        if (off>data.size() || n>data.size()-off) return false;
        memcpy(p,data.data()+off,n); return true;
    };
    assert(identity(m,read));
    data[body+0x9d]=66; assert(!identity(m,read)); data[body+0x9d]=67;
    data[body+76]=1; assert(!identity(m,read)); data[body+76]=0;
    data[content+280]=1; assert(!identity(m,read)); data[content+280]=0;
    assert(identity(m,read));
    write(24,0xffffffffffffffffull,8); assert(!identity(m,read));
}
