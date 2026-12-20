#include "../../source/manga.cpp"
#include "../../source/formats/cbz/cbz_worker.cpp"
#include <cassert>
CbzArchiveReader::CbzArchiveReader():archive_(nullptr){}
CbzArchiveReader::~CbzArchiveReader(){}
namespace manga_online {
bool CachedPage(const CbzPageEntry &){return false;}
const char* Folder(){return "manga-online:";}
bool IsVirtual(const std::string &s){return s.compare(0,14,"manga-online:/")==0;}
}
using namespace m3;
struct Net {
 int calls=0;
 bool abort=false;
 bool get(string url,string &html,string,string*,long timeout,u64 end){assert(end>osGetTime());
  ++calls;
  if(calls==1){assert(timeout==9);cancel=abort;return false;}
  assert(url==P+"/manga/1/nana" && timeout==9);
  html="<a href='/chapters/1-2/nana-chapter-2'><a href='/chapters/1-1/nana-chapter-1'>";
  return true;
 }
};
void menuTests(){
 string a=K+"/manga/nana.123", b=P+"/manga/1/nana",c=P+"/manga/2/nana";
 map<string,string> alt;
 List raw={a,b,"local.cbz"};
 auto h=groupedHistory(raw,alt);
 assert(raw.size()==3 && h.size()==2 && h.front()==a && h.back()=="local.cbz" && alt[a]==b);
 assert(groupedHistory({a,b,c},alt).size()==3);
 assert(groupedHistory({b,c},alt).size()==2);
 assert(groupedHistory({b,a},alt)[0]==b && alt[b]==a);
 Net net;string html,u=a;
 auto chapters=fetchSeries(net,u,html,b);
 assert(net.calls==2 && u==b && chapters.size()==2);
 assert(resumeIndex(b,chapters,{b,filename(b,chapters[1])})==1);
 assert(resumeIndex(b,chapters,{a,filename(b,chapters[1])})==0);
 Net cancelled;cancelled.abort=true;u=a;
 assert(fetchSeries(cancelled,u,html,b).empty() && cancelled.calls==1 && u==a);
 cancel=false;
 assert(extractCoverUrl("<meta property='og:image' content='/img/cover.jpg'>",P)==P+"/img/cover.jpg");
 assert(coverUrl("//cdn.test/test.jpg",P)=="https://cdn.test/test.jpg");
 assert(coverUrl("data:image/abc",P).empty());
 assert(coverUrl("javascript:x",P).empty());
 discover("<a href='/manga/1/nana'><img data-src='/art/nana.jpg'></a>",P);
 assert(images.at(b)==P+"/art/nana.jpg");
 images.clear();
 discover("<a href = '/manga/1/nana'>Nana</a><a href = '/manga/1/nana/'><img data-src='/art/right.jpg'></a>",P);
 assert(images.at(b)==P+"/art/right.jpg");
 discover("<a href='/manga/2/nana'>No image</a>",P);
 assert(!images.count(c));
}
void finish(Book::CbzState::CbzWorker &w,int pixels){
 auto &slot=w.result_slot;
 slot.page=w.job_page_index;slot.zoom_index=w.job_zoom_index;
 for(auto *bitmap:{&slot.preview,&slot.interactive}){
  bitmap->page=slot.page;bitmap->zoom_index=slot.zoom_index;
  bitmap->bitmap_width=pixels;bitmap->bitmap_height=1;bitmap->pixels.resize(pixels);
 }
 w.job_pending=false;w.job_result=true;
}
void workerTests(){
 Book::CbzState s;
 Book::CbzState::CbzWorker w;
 s.archive_path="manga-online:/Online - test.cbz";s.worker=&w;s.page_count=50;
 s.requested=0;
 PumpCbzPreloadWorker(&s,0);
 for(int i=0;i<8;i++){
  assert(w.job_submitted && w.job_page_index==i);
  finish(w,200);
  PumpCbzPreloadWorker(&s,0);
  if(i==0)ResetCbzAdjacentSlot(&s.next_slot); // Reader promotes page zero immediately.
 }
 assert(!w.job_submitted && s.future.size()==6);
 assert(OpeningCount15(s,0)==0);
 s.current_interactive=s.next_slot.interactive;s.current_preview=s.next_slot.preview;
 s.current_interactive.page=0;s.current_preview.page=0;
 assert(OpeningCount15(s,0)==3);
 s.current_interactive.page=-1;s.current_preview.page=-1;
 // Fill the side cache, then submit an oversized distant page.
 Book::CbzState limited;
 limited.viewport.zoom_index=0;
 for(int page=2;page<=7;++page){
  Slot slot;slot.page=page;slot.zoom_index=0;
  slot.interactive.pixels.resize(512*1024);
  keepFuture(&limited,slot,0);
 }
 assert(limited.future.size()==4 && limited.future.front().page==2 && limited.future.back().page==5);
 // A parallel transfer owns the selected page until it publishes.
 w.ahead.busy.store(true);w.ahead.page=30;
 s.requested=30;PumpCbzPreloadWorker(&s,30);
 assert(!w.job_submitted && s.preload_pending);
 w.ahead.busy.store(false);
 s.requested=30;PumpCbzPreloadWorker(&s,30);
 assert(w.job_page_index==30);
 s.requested=31;PumpCbzPreloadWorker(&s,31);
 assert(w.cancel.load());
 finish(w,16);PumpCbzPreloadWorker(&s,31);
 assert(w.job_page_index==31 && !w.cancel.load());
 w.job_pending=false;w.job_result=false;
 assert(PumpCbzPreloadWorker(&s,31)==CbzPreloadPumpResult::Integrated);
 assert(s.failed_page==31);
 for(int i=0;i<10000;i++){
  int p=(i*17)%50;
  if(w.job_submitted)finish(w,256);
  s.requested=p;PumpCbzPreloadWorker(&s,p);
  assert(w.job_page_index>=0 && w.job_page_index<50);
  size_t total=0;std::set<int> seen;
  for(auto &slot:s.future){
   assert(seen.insert(slot.page).second);
   total+=2*(slot.preview.pixels.capacity()+slot.interactive.pixels.capacity());
  }
  assert(total<=4u*1024*1024);
 }
}
int main(){menuTests();workerTests();puts("PASS AUDIT09 history, covers, fallback, cancellation and scheduler");}
