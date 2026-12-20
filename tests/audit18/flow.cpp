#include "../../source/manga.cpp"
#include "formats/cbz/cbz_state.h"
#include <cassert>
#include <fstream>
namespace manga_online {
const char* Folder(){return "manga-online:";}
bool IsVirtual(const std::string &s){return s.compare(0,14,"manga-online:/")==0;}
bool InitNetwork(){return false;}
bool Prime15(const std::string&,const std::string&,const std::string&){return false;}
std::string opened;
void Prepare(const std::string&,const std::string&u,const std::vector<std::string>&){opened=u;}
}
CbzArchiveReader::CbzArchiveReader():archive_(nullptr){}
CbzArchiveReader::~CbzArchiveReader(){}
namespace battery_utils {bool ReadBatteryState(u8*,bool*,bool*){return false;}}
fixed_layout_gpu::TextureCache::~TextureCache(){}
struct FakeBook {
 int page=3;const char *GetFileName(){return "sample";}
 void SetPosition(int p){page=p;}int GetPageCount(){return 29;}
};
using namespace m3;
int main(){
 {
  Prediction17 r; r.select("series");r.chapter=string(P)+"/chapters/test";
  r.page=2;r.total=3;
  List urls={"https://example.invalid/a.jpg","https://example.invalid/b.jpg","https://example.invalid/c.jpg"};
  r.seed(r.chapter,urls,osGetTime());assert(r.valid(r.chapter)&&r.job.imageUrl==urls[2]);
  auto old=r.chapter;r.select("other");r.accept(urls[2],"late",false);assert(r.job.images16.empty());
  r.chapter=old;r.page=9;r.total=3;r.seed(old,urls,osGetTime());assert(r.job.imageUrl==urls[0]);
  r.reset();assert(!r.valid(old));
 }

 {
  Prediction17 r;
  r.select("a");r.chapter=string(P)+"/chapters/test";
  r.page=1;r.total=2;
  string html="<img class='js-page' src='https://example.invalid/a.jpg'><img class='js-page' src='https://example.invalid/b.jpg'>";
  r.accept(r.chapter,html,false);
  assert(r.valid(r.chapter)&&r.job.imageUrl=="https://example.invalid/b.jpg");
  r.accept(r.job.imageUrl,"bytes",false);
  assert(r.job.images16.size()==1);
  r.select("b");assert(r.job.images16.empty()&&r.job.urls.empty());
  r.chapter=string(P)+"/chapters/other";r.page=1;r.total=5;
  r.accept(r.chapter,html,false);
  assert(r.job.imageUrl=="https://example.invalid/a.jpg");
 }
 for(int count=1;count<801;++count)for(int page=0;page<count;++page)
  assert((direction16(page,count)==1)==(count-page-1<=5));
 {
  Adjacent15 test;test.urls={"a","b","c","d"};
  for(int i=0;i<3;i++){assert(test.candidate()==test.urls[i]);++test.cursor;}
  assert(test.candidate().empty());test.reverse=true;test.cursor=0;
  assert(test.candidate()=="d");test.cursor++;assert(test.candidate()=="c");
  test.cursor++;assert(test.candidate().empty());
  string block(3*1024*1024,'x');
  assert(test.receive16(&block[0],1,block.size(),&test)==block.size());
  assert(!test.receive16(&block[0],1,1,&test));
  test.images16["a"].swap(test.body);test.images16["b"]=block;
  assert(!test.receive16(&block[0],1,1,&test));
 }
 puts("PASS 320400 positions, next three, previous two, 6 MiB cap");
 auto &pass=passage15();auto &s=session;
 string u=P+"/manga/1/nana",root=P+"/chapters/1-";
 List seriesList={root+"1/nana-chapter-1",root+"15/nana-chapter-1.5",root+"2/nana-chapter-2"};
 s.parent=u;s.chapters={seriesList[1]};s.single=true;
 assert(!expand15({seriesList[0]}));assert(expand15(seriesList)&&s.pos==1);
 pass.enabled=true;pass.zoom=4;
 pass.request(1,2,6,2);assert(pass.edge==0);
 pass.request(1,5,6,4);assert(pass.edge==0);
 shown12().file="Online - "+filename(u,seriesList[1]);shown12().page=5;shown12().count=6;
 adjacent15.prepared=seriesList[2];adjacent15.urls={"https://example.invalid/i.jpg"};adjacent15.stamp=osGetTime();
 pass.request(1,5,6,5);assert(tick15()==1&&s.pos==2&&pass.entry==1&&pass.fast16&&pass.restoreZoom==4);
 assert(manga_online::opened==seriesList[2]&&manga_online::IsVirtual(autoTarget15));
 FakeBook book;Progress12 r;r.file="sample";r.count=29;r.page=13;r.restore(&book);assert(book.page==0);
 string local=filename(u,seriesList[1]);std::ofstream(paths::GetBookDir()+"/"+local).put('x');
 pass.enabled=true;shown12().page=0;pass.request(-1,0,6,0);
 assert(tick15()==1&&autoTarget15==local&&s.pos==1);r.restore(&book);assert(book.page==28);
 assert(save("index15"+idof(u),{u,seriesList[0],seriesList[1],seriesList[2]}));
 s.chapters.clear();s.parent.clear();bind15(local);assert(s.pos==1&&s.parent==u&&pass.enabled);
 pass.entry=0;r.restore(&book);assert(book.page==13);
 s.pos=0;pass.request(-1,0,6,0);assert(tick15()==-1&&s.pos==0);
 s.pos=2;shown12().page=5;pass.request(1,5,6,5);assert(tick15()==-1&&s.pos==2);
 Book::CbzState state;state.page_count=9;
 assert(OpeningWait15(state,3,0,100));assert(!OpeningWait15(state,3,1,1000));
 assert(!OpeningWait15(state,3,2,3499));assert(!OpeningWait15(state,3,2,3500));
 state.opening15=true;state.firstReady15=0;
 assert(!OpeningWait15(state,3,3,1200));
 state.start15=-1;state.opening15=true;assert(!OpeningWait15(state,8,1,1200));
 puts("PASS Continuar, fractional chapters, forward/back, local preference, edges, progress and immediate first frame");
}
