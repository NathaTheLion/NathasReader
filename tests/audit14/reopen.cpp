#include "../../source/shared/manga_online.cpp"
#include <cassert>
#include <fstream>
int main(){
 using namespace manga_online;
 std::vector<std::string> urls={"https://example.invalid/a","https://example.invalid/b"};
 Prepare("test.cbz","chapter1",urls);
 CbzPageEntry first;first.path=urls[0];
 cache.push_front(Cached{first.path,{1,2,3}});cacheBytes=3;
 Prepare("test.cbz","chapter1",urls);
 assert(cacheBytes==3 && CachedPage(first));
 std::vector<unsigned char> data;
 assert(Read(first,&data,3)&&data.size()==3&&data[2]==3);
 assert(!Read(first,&data,2));
 urls[1]+="2";
 Prepare("test.cbz","chapter1",urls);assert(!CachedPage(first)&&cacheBytes==0);
 cache.push_front(Cached{first.path,{1}});cacheBytes=1;
 Prepare("test.cbz","chapter2",urls);assert(!CachedPage(first)&&cacheBytes==0);
 std::ifstream jpg("tests/audit10/bands.jpg",std::ios::binary);
 std::string bytes((std::istreambuf_iterator<char>(jpg)),{});
 assert(!Prime15("chapter1",first.path,bytes));
 assert(!Prime15("chapter2","https://other.invalid/img",bytes));
 assert(!Prime15("chapter2",first.path,"truncated"));
 assert(Prime15("chapter2",first.path,bytes));
 assert(Read(first,&data,bytes.size())&&data.size()==bytes.size());
 puts("PASS warm reopen, byte limit, changed URLs and chapter invalidation");
}
