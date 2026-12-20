#include "../../source/formats/cbz/cbz_worker.cpp"
#include <cassert>
#include <thread>
CbzArchiveReader::CbzArchiveReader():archive_(nullptr){}
CbzArchiveReader::~CbzArchiveReader(){}
namespace manga_online {
Connection::~Connection(){}
bool CachedPage(const CbzPageEntry &){return false;}
std::atomic<int> calls{0};
bool Read(const CbzPageEntry &entry,std::vector<unsigned char>*,size_t cap,const std::atomic<bool> *cancel,Connection*){
 assert(entry.path==(calls==0?"page2":"page3") && cap==3145728);
 ++calls;
 if(calls==2)while(!cancel->load())std::this_thread::yield();
 return !cancel->load();
}
}
int main(){
 Book::CbzState s;
 Book::CbzState::CbzWorker w;
 s.worker=&w;s.entries.resize(4);s.entries[2].path="page2";s.entries[3].path="page3";s.window14=2;
 w.job_submitted=true;w.job_page_index=1;
 auto &a=w.ahead;
 LightEvent_Init(&a.wake,RESET_STICKY);
 a.thread=threadCreate(aheadRun13,&a,196608u,49,-2,false);
 s.requested=0;pumpAhead13(&s,0);assert(!a.busy.load());
 s.requested=-1;pumpAhead13(&s,0);
 while(a.busy.load())std::this_thread::yield();
 for(int i=0;i<1000;i++)pumpAhead13(&s,0);
 assert(a.ok&&manga_online::calls==1);
 s.window14=3;pumpAhead13(&s,0);
 while(manga_online::calls!=2)std::this_thread::yield();
 stopAhead13(a);assert(threadJoin(a.thread,UINT64_MAX)==0);
 threadFree(a.thread);assert(!a.ok);
 puts("PASS parallel page, deduplication and shutdown during transfer");
}
