#include "manga_online.h"
#include "manga_parse.h"
#include "manga_policy.h"
#include <cassert>
int main(){using namespace m3;
 assert(attr("<img data-src = 'abc' src='def'>","src")=="def");
 assert(policy::WithinResponseLimit("",1,8,8));
 assert(!policy::WithinResponseLimit("123",2,3,8));
 assert(!policy::ValidPageSource(4096,4096));
 assert(policy::ValidPageSource(1000,2000));
 assert(links("<a href = '/manga/1/test'>",P).size()==1);
 using namespace manga_online;
 assert(IsVirtual("manga-online:/Online - test.cbz"));
 assert(!IsVirtual("sdmc:/book/test.cbz"));
 std::vector<CbzPageEntry> entries;
 Prepare("Online - test.cbz","https://example.com/chapter",{"https://example.com/2.jpg","https://example.com/1.jpg"});
 assert(!Index("manga-online:/wrong.cbz",&entries));
 assert(Index("manga-online:/Online - test.cbz",&entries));
 assert(entries.size()==2 && entries[0].path=="https://example.com/2.jpg");
 assert(entries[1].normalized_path=="https://example.com/chapter");
 std::vector<unsigned char> bytes;
 CbzPageEntry invalid; invalid.path="http://example.com";
 assert(!Read(invalid,&bytes,1024));
}
