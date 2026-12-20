#include "../../source/formats/cbz/cbz_worker.cpp"
#include <cassert>
#include <thread>
CbzArchiveReader::CbzArchiveReader():archive_(nullptr){}
CbzArchiveReader::~CbzArchiveReader(){}
namespace manga_online {
Connection::~Connection(){}
bool CachedPage(const CbzPageEntry &){return false;}
std::atomic<int> calls{0};
bool Read(const CbzPageEntry &entry,std::vector<unsigned char>*,size_t,const std::atomic<bool>*,Connection*){
 assert(entry.path==(calls==0?"page8":"page9"));++calls;return true;
}
}
int main(){
 Book::CbzState s;
 Book::CbzState::CbzWorker w;
 s.worker=&w;s.entries.resize(30);s.entries[8].path="page8";s.entries[9].path="page9";
 s.start15=7;s.requested=7;s.page_count=30;
 w.job_submitted=true;w.job_page_index=7;
 auto &a=w.ahead;
 LightEvent_Init(&a.wake,RESET_STICKY);
 a.thread=threadCreate(aheadRun13,&a,196608u,49,-2,false);
 for(int i=0;i<1000;++i)pumpAhead13(&s,7);
 assert(!a.busy.load()&&manga_online::calls==0);
 w.received17.store(true);
 for(int i=1;i<=2;++i){
  pumpAhead13(&s,7);
  while(a.busy.load())std::this_thread::yield();
  assert(manga_online::calls==i);
 }
 for(int i=0;i<1000;i++)pumpAhead13(&s,7);
 assert(manga_online::calls==2);
 stopAhead13(a);assert(threadJoin(a.thread,UINT64_MAX)==0);threadFree(a.thread);
 puts("PASS exclusive first download, page 7 decoding while pages 8 and 9 are fetched once");
}
