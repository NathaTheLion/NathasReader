#include "manga_online.h"
#include "manga_policy.h"
#include "manga_audit19.h"
#include "stb_image.h"
#include <3ds.h>
#include <curl/curl.h>
#include <malloc.h>
#include <cstdlib>
#include <algorithm>
#include <list>
#include <set>
#include <cstdio>
#include <new>
#include <string>
#include <vector>
#include <time.h>
namespace manga_online {
namespace {
struct Service {
 u32 *mem = nullptr; bool ready = false; LightLock lock,logLock;
 Service() { LightLock_Init(&lock); LightLock_Init(&logLock); }
 ~Service() {
  if (ready) { curl_global_cleanup(); socExit(); }
  free(mem);
 }
};
Service &service() { static Service s; return s; }
struct Guard { LightLock *l; explicit Guard(LightLock *v):l(v){LightLock_Lock(l);} ~Guard(){LightLock_Unlock(l);} };
std::string identity, referer;
std::vector<std::string> pages;
struct Cached { std::string url; std::vector<unsigned char> bytes; };
std::list<Cached> cache;
size_t cacheBytes=0; unsigned generation=0;
size_t budget=12u*1024u*1024u;
size_t maxPages=12;
const size_t kAdoptedCap = 3u*1024u*1024u;

// A matching in-flight predictive transfer handed over by the main thread.
// Only the claiming reader touches CURL handle/multi/body after handoff.
struct Transfer19 {
 std::string url, referer, body;
 CURLM *multi = nullptr;
 CURL *handle = nullptr;
 uint32_t transferId=0;
 uint64_t started = 0;
 unsigned generation = 0;
 bool claimed = false;
};
std::list<Transfer19*> adopted19;
std::set<uint32_t> transferSeen19;

struct Sink { std::vector<unsigned char> *bytes; size_t cap; const std::atomic<bool> *cancelFlag; };
int Progress(void* opaque,curl_off_t,curl_off_t,curl_off_t,curl_off_t){const auto flag=static_cast<Sink*>(opaque)->cancelFlag;return flag && flag->load(std::memory_order_acquire); }
size_t Receive(char *data,size_t size,size_t n,void *opaque) {
 Sink &s=*static_cast<Sink*>(opaque);
 if (!size || !n) return 0;
 if (s.bytes->size()>s.cap || n>(s.cap-s.bytes->size())/size) return 0;
 size_t count=size*n; const unsigned char *p=reinterpret_cast<unsigned char*>(data);
 const size_t needed=s.bytes->size()+count;
 if(needed>s.bytes->capacity())s.bytes->reserve(std::min(s.cap,std::max(needed,s.bytes->capacity()*2)));
 s.bytes->insert(s.bytes->end(),p,p+count); return count;
}
uint32_t UrlHash(const std::string &url){
 uint32_t hash=2166136261u;
 for(unsigned char c:url)hash=(hash^c)*16777619u;
 return hash;
}
void SleepTick(){
#ifdef __3DS__
 svcSleepThread(2000000LL);
#else
 struct timespec ts={0,2000000};
 nanosleep(&ts,nullptr);
#endif
}
void DetachTransfer(Transfer19 *t){
 if(!t)return;
 if(t->multi&&t->handle)curl_multi_remove_handle(t->multi,t->handle);
 if(t->handle){curl_easy_cleanup(t->handle);t->handle=nullptr;}
 if(t->multi){curl_multi_cleanup(t->multi);t->multi=nullptr;}
}
size_t ReceiveTransfer(char *ptr,size_t size,size_t n,void *opaque){
 Transfer19 *t=static_cast<Transfer19*>(opaque);
 if(!t||!size||!n)return 0;
 if(t->body.size()>kAdoptedCap || n>(kAdoptedCap-t->body.size())/size)return 0;
 t->body.append(ptr,size*n);return size*n;
}
void StoreCacheLocked(const std::string &url,const std::vector<unsigned char> &bytes){
 if(bytes.size()>budget/2)return;
 for(auto i=cache.begin();i!=cache.end();++i)if(i->url==url){cacheBytes-=i->bytes.size();cache.erase(i);break;}
 while(!cache.empty()&&(cache.size()>=maxPages||cacheBytes+bytes.size()>budget)){cacheBytes-=cache.back().bytes.size();cache.pop_back();}
 cache.push_front(Cached{url,bytes});cacheBytes+=bytes.size();
}
bool AdoptHookImpl(AdoptedTransferSource &src){
 if(src.url.empty()||!src.multi||!src.handle)return false;
 {Guard guard(&service().lock);
  if(src.referer!=referer||std::find(pages.begin(),pages.end(),src.url)==pages.end())return false;
 }
 Transfer19 *t=new (std::nothrow) Transfer19;
 if(!t){
  audit19::allocFailure("adopt_transfer",sizeof(Transfer19),"no_memory");
  return false;
 }
 t->transferId=src.transferId;t->url=src.url;t->referer=src.referer;t->started=src.started;
 t->multi=static_cast<CURLM*>(src.multi);t->handle=static_cast<CURL*>(src.handle);
 t->body.swap(src.body);
 curl_easy_setopt(t->handle,CURLOPT_WRITEFUNCTION,ReceiveTransfer);
 curl_easy_setopt(t->handle,CURLOPT_WRITEDATA,t);
 {
  Guard guard(&service().lock);
  t->generation=generation;
  adopted19.push_back(t);
 }
 audit19::eventf("adopt_transfer",-1,"url_id=%08x bytes=%lu",UrlHash(t->url),(unsigned long)t->body.size());
 return true;
}
bool WarmImpl(const std::string &chapter,const std::string &url){
 Guard guard(&service().lock);
 if(chapter!=referer)return false;
 for(const auto &item:cache)if(item.url==url)return true;
 return false;
}
// Claimed transfers belong to the worker. Clean up other handles outside the cache lock.
void DropImpl(){
 std::list<Transfer19*> retired;
 {
  Guard guard(&service().lock);
  for(auto it=adopted19.begin();it!=adopted19.end();){
   auto current=it++;
   if(!(*current)->claimed)retired.splice(retired.end(),adopted19,current);
  }
 }
 for(auto t:retired){
  audit19::prediction("release_transfer",-1,UrlHash(t->url),"stale");
  DetachTransfer(t);delete t;
 }
}
void InstallHook(){ adoptHook()=&AdoptHookImpl;warmHook()=&WarmImpl;releaseHook()=&DropImpl; }
bool FinishAdopted(Transfer19 *t,const CbzPageEntry &entry,std::vector<unsigned char> *out,size_t max_bytes,const std::atomic<bool> *cancelFlag){
 const uint32_t urlId=UrlHash(entry.path);
 const size_t initial=t->body.size();
 CURLcode rc=CURLE_OK;bool done=false;
 // Keep the original libcurl deadline. A busy socket can wake hundreds
 // of times in a fraction of a second, so iterations are not a timer.
 while(!done){
  if(cancelFlag&&cancelFlag->load(std::memory_order_acquire)){
   // No curl call is executing. A replacement reader may reclaim this same
   // multi and prefix. Menu, shutdown and generation changes retire it.
   Guard guard(&service().lock);
   if(t->generation==generation && osGetTime()-t->started<15000){
    audit19::httpf("transfer_park open_id=%llu transfer_id=%u bytes=%lu url_id=%08x\n",
       (unsigned long long)audit19::currentId(),(unsigned)t->transferId,(unsigned long)t->body.size(),urlId);
    t->claimed=false;return false;
   }
   rc=CURLE_ABORTED_BY_CALLBACK;break;
  }
  int running=0;
  CURLMcode mc=curl_multi_perform(t->multi,&running);
  if(mc!=CURLM_OK){rc=CURLE_FAILED_INIT;break;}
  if(!running){
   int pending=0;CURLMsg *msg=nullptr;
   while((msg=curl_multi_info_read(t->multi,&pending)))if(msg->msg==CURLMSG_DONE&&msg->easy_handle==t->handle){rc=msg->data.result;done=true;break;}
   if(!done)rc=CURLE_RECV_ERROR;
   break;
  }
  int numfds=0;
  if(curl_multi_wait(t->multi,nullptr,0,50,&numfds)!=CURLM_OK){rc=CURLE_RECV_ERROR;break;}
  if(!numfds)SleepTick();
 }
 if(!done&&rc==CURLE_OK)rc=CURLE_OPERATION_TIMEDOUT;
 long status=0;if(t->handle)curl_easy_getinfo(t->handle,CURLINFO_RESPONSE_CODE,&status);
 double dns=0,tcp=0,tls=0,first=0,total=0;long connections=0;
 if(t->handle){
  curl_easy_getinfo(t->handle,CURLINFO_NAMELOOKUP_TIME,&dns);
  curl_easy_getinfo(t->handle,CURLINFO_CONNECT_TIME,&tcp);
  curl_easy_getinfo(t->handle,CURLINFO_APPCONNECT_TIME,&tls);
  curl_easy_getinfo(t->handle,CURLINFO_STARTTRANSFER_TIME,&first);
  curl_easy_getinfo(t->handle,CURLINFO_TOTAL_TIME,&total);
  curl_easy_getinfo(t->handle,CURLINFO_NUM_CONNECTS,&connections);
 }
 int w=0,hgt=0,n=0;
 bool image=rc==CURLE_OK&&status==200&&!t->body.empty()&&stbi_info_from_memory(reinterpret_cast<const unsigned char*>(t->body.data()),(int)t->body.size(),&w,&hgt,&n);
 bool ok=image&&m3::policy::ValidPageSource(w,hgt);
 if(ok&&t->body.size()>max_bytes)ok=false;
 audit19::httpf("transfer19 open_id=%llu url_id=%08x source=prediction_reuse transfer_id=%u status=%ld curl=%d start_bytes=%lu bytes=%lu dns_ms=%ld connect_ms=%ld tls_ms=%ld first_ms=%ld total_ms=%ld new=%ld duplicate=0\n",
   (unsigned long long)audit19::currentId(),urlId,(unsigned)t->transferId,status,(int)rc,(unsigned long)initial,(unsigned long)t->body.size(),
   long(dns*1000),long(tcp*1000),long(tls*1000),long(first*1000),long(total*1000),connections);
 if(!ok||rc!=CURLE_OK||status!=200||t->body.empty()){
  const char *reason=rc==CURLE_ABORTED_BY_CALLBACK?"cancel":rc!=CURLE_OK?"transfer":status!=200?"http":t->body.empty()?"empty":t->body.size()>max_bytes?"limit":image?"dimensions":"format";
  audit19::httpf("page19 open_id=%llu url_id=%08x status=%ld curl=%d bytes=%lu reason=%s source=prediction_reuse\n",
    (unsigned long long)audit19::currentId(),urlId,status,(int)rc,(unsigned long)t->body.size(),reason);
  {Guard guard(&service().lock);adopted19.remove(t);}
  DetachTransfer(t);delete t;
  return false;
 }
 std::vector<unsigned char> bytes(t->body.begin(),t->body.end());
 bool genOk=false;size_t cachedTotal=0;int cachedPages=0;
 {
  Guard guard(&service().lock);
  if(t->generation==generation){genOk=true;StoreCacheLocked(entry.path,bytes);cachedTotal=cacheBytes;cachedPages=(int)cache.size();}
  adopted19.remove(t);
 }
 DetachTransfer(t);delete t;
 if(!genOk){
  audit19::httpf("page19 open_id=%llu url_id=%08x status=%ld curl=%d bytes=%lu reason=generation source=prediction_reuse\n",
    (unsigned long long)audit19::currentId(),urlId,status,(int)CURLE_OK,(unsigned long)bytes.size());
  return false;
 }
 out->swap(bytes);
 audit19::httpf("cache19 open_id=%llu url_id=%08x result=store source=prediction_reuse bytes=%lu cache_bytes=%lu cache_pages=%d\n",
   (unsigned long long)audit19::currentId(),urlId,(unsigned long)out->size(),(unsigned long)cachedTotal,cachedPages);
 return true;
}
}
const char *Folder(){return "manga-online:";}
bool IsVirtual(const std::string &p){return p.compare(0,14,"manga-online:/")==0;}
bool InitNetwork(){
 InstallHook();DropImpl();
 Service &s=service(); Guard guard(&s.lock); if(s.ready)return true;
 s.mem=static_cast<u32*>(memalign(4096,1024*1024));
 if(!s.mem){audit19::allocFailure("network_buffer",1024*1024,"no_memory");return false;}
 if(R_FAILED(socInit(s.mem,1024*1024))){free(s.mem);s.mem=nullptr;return false;}
 if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK){socExit();free(s.mem);s.mem=nullptr;return false;}
 s.ready=true;return true;
}
void Prepare(const std::string &file,const std::string &chapter,const std::vector<std::string> &urls){
 InstallHook();DropImpl();
 bool new3ds=false;APT_CheckNew3DS(&new3ds);
 Guard guard(&service().lock);
 budget=new3ds?12u*1024u*1024u:4u*1024u*1024u;
 maxPages=new3ds?12:3;
 const std::string next=std::string(Folder())+"/"+file;
 if(identity!=next || referer!=chapter || pages!=urls){
  cache.clear();cacheBytes=0;transferSeen19.clear();
 }
 identity=next;referer=chapter;pages=urls;++generation;

}
bool Index(const std::string &path,std::vector<CbzPageEntry> *entries){
 Guard guard(&service().lock); if(!entries||path!=identity||pages.empty())return false;
 entries->clear();entries->reserve(pages.size());
 for(const auto &url:pages){CbzPageEntry e;e.path=url;e.normalized_path=referer;entries->push_back(e);}return true;
}
Connection::~Connection(){if(handle){curl_easy_cleanup(static_cast<CURL*>(handle));}}
bool Read(const CbzPageEntry &entry,std::vector<unsigned char> *out,size_t max_bytes,const std::atomic<bool> *cancelFlag, Connection *connection){
 if(!out||entry.path.compare(0,8,"https://")!=0)return false;
 out->clear(); const uint32_t urlId=UrlHash(entry.path);
 unsigned gen=0;
 bool cacheHit=false,cacheOversize=false;std::vector<unsigned char> cachedBytes;size_t cachedSize=0;
 size_t hitCacheBytes=0;int hitCachePages=0;
 Transfer19 *claimed=nullptr;
 bool missLogged=false;bool busyLogged=false;
 for(int spins=0;;++spins){
  bool busy=false;
  {
   Guard guard(&service().lock);
   gen=generation;
   for(auto i=cache.begin();i!=cache.end();++i)if(i->url==entry.path){
    cacheHit=true;cachedSize=i->bytes.size();
    if(cachedSize>max_bytes){cacheOversize=true;break;}
    cachedBytes=i->bytes;
    if(!cacheOversize){cache.splice(cache.begin(),cache,i);hitCacheBytes=cacheBytes;hitCachePages=(int)cache.size();}
    break;
   }
   if(!cacheHit){
    for(auto it=adopted19.begin();it!=adopted19.end();++it)if((*it)->generation==gen&&(*it)->url==entry.path&&(*it)->referer==entry.normalized_path){
     if(!(*it)->claimed){(*it)->claimed=true;claimed=*it;}
     else busy=true;
     break;
    }
   }
  }
  if(cacheHit||claimed||!busy)break;
  if(!missLogged){
   audit19::httpf("cache19 open_id=%llu url_id=%08x result=miss source=prediction\n",(unsigned long long)audit19::currentId(),urlId);
   missLogged=true;
  }
  if(!busyLogged){
   audit19::httpf("transfer_wait open_id=%llu url_id=%08x reason=adopted_claimed\n",(unsigned long long)audit19::currentId(),urlId);
   busyLogged=true;
  }
  if(cancelFlag&&cancelFlag->load(std::memory_order_acquire))return false;
  if(spins>=7500){
   audit19::httpf("transfer_wait_timeout open_id=%llu url_id=%08x\n",(unsigned long long)audit19::currentId(),urlId);
   return false;
  }
  SleepTick();
 }
 if(cacheHit){
  if(cacheOversize){
   audit19::httpf("cache19 open_id=%llu url_id=%08x result=hit_rejected bytes=%lu limit=%lu cache_bytes=%lu cache_pages=%d\n",(unsigned long long)audit19::currentId(),urlId,(unsigned long)cachedSize,(unsigned long)max_bytes,(unsigned long)hitCacheBytes,hitCachePages);
   return false;
  }
  audit19::httpf("cache19 open_id=%llu url_id=%08x result=hit bytes=%lu cache_bytes=%lu cache_pages=%d\n",(unsigned long long)audit19::currentId(),urlId,(unsigned long)cachedSize,(unsigned long)hitCacheBytes,hitCachePages);
  out->swap(cachedBytes);return true;
 }
 if(claimed){
  audit19::httpf("transfer_reuse open_id=%llu url_id=%08x source=prediction state=claimed bytes=%lu\n",(unsigned long long)audit19::currentId(),urlId,(unsigned long)claimed->body.size());
  if(FinishAdopted(claimed,entry,out,max_bytes,cancelFlag))return true;
  if(cancelFlag&&cancelFlag->load(std::memory_order_acquire))return false;
  {Guard guard(&service().lock);if(gen!=generation)return false;}
  // A speculative image may exceed 3 MiB. Allow one ordinary reader attempt.
  audit19::httpf("prediction_fallback open_id=%llu url_id=%08x\n",(unsigned long long)audit19::currentId(),urlId);
  out->clear();missLogged=true;
 }
 if(!missLogged)audit19::httpf("cache19 open_id=%llu url_id=%08x result=miss\n",(unsigned long long)audit19::currentId(),urlId);
 if(!InitNetwork())return false;
 const unsigned transferId=audit19::nextTransfer();
 Sink sink{out,std::min(max_bytes,m3::policy::kMaxResponseBytes),cancelFlag};
 Connection once;
 Connection &transport = connection ? *connection : once;
 if(!transport.handle)transport.handle=curl_easy_init();
 CURL *h=static_cast<CURL*>(transport.handle);
 if(!h){audit19::allocFailure("curl_connection",sizeof(void*),"curl_easy_init");return false;}
 curl_easy_reset(h);
 curl_easy_setopt(h,CURLOPT_URL,entry.path.c_str());
 curl_easy_setopt(h,CURLOPT_REFERER,entry.normalized_path.c_str());
 curl_easy_setopt(h,CURLOPT_CAINFO,"romfs:/ca.pem");
 curl_easy_setopt(h,CURLOPT_PROTOCOLS_STR,"https");curl_easy_setopt(h,CURLOPT_REDIR_PROTOCOLS_STR,"https");
 curl_easy_setopt(h,CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(h,CURLOPT_MAXREDIRS,4L);
 curl_easy_setopt(h,CURLOPT_CONNECTTIMEOUT,8L);curl_easy_setopt(h,CURLOPT_TIMEOUT,15L);
 curl_easy_setopt(h,CURLOPT_NOSIGNAL,1L);
 curl_easy_setopt(h,CURLOPT_XFERINFOFUNCTION,Progress);curl_easy_setopt(h,CURLOPT_XFERINFODATA,&sink);curl_easy_setopt(h,CURLOPT_NOPROGRESS,0L);
 curl_easy_setopt(h,CURLOPT_IPRESOLVE,CURL_IPRESOLVE_V4);
 curl_easy_setopt(h,CURLOPT_USERAGENT,"Manga3DS/0.1.1 (manga-cli)");
 curl_easy_setopt(h,CURLOPT_WRITEFUNCTION,Receive);curl_easy_setopt(h,CURLOPT_WRITEDATA,&sink);
 bool duplicate=false;
 {Guard guard(&service().lock);if(!transferSeen19.insert(urlId).second)duplicate=true;}
 audit19::httpf("transfer_start open_id=%llu url_id=%08x source=network duplicate=%d\n",(unsigned long long)audit19::currentId(),urlId,duplicate?1:0);
 CURLcode rc=curl_easy_perform(h);long status=0;curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&status);
 double dns=0,tcp=0,tls=0,first=0,total=0;long connections=0;
 curl_easy_getinfo(h,CURLINFO_NAMELOOKUP_TIME,&dns);
 curl_easy_getinfo(h,CURLINFO_CONNECT_TIME,&tcp);
 curl_easy_getinfo(h,CURLINFO_APPCONNECT_TIME,&tls);
 curl_easy_getinfo(h,CURLINFO_STARTTRANSFER_TIME,&first);
 curl_easy_getinfo(h,CURLINFO_TOTAL_TIME,&total);
 curl_easy_getinfo(h,CURLINFO_NUM_CONNECTS,&connections);
 curl_easy_reset(h);
 audit19::httpf("transfer19 open_id=%llu url_id=%08x source=network transfer_id=%u status=%ld curl=%d bytes=%lu dns_ms=%ld connect_ms=%ld tls_ms=%ld first_ms=%ld total_ms=%ld new=%ld duplicate=%d\n",
   (unsigned long long)audit19::currentId(),urlId,transferId,status,(int)rc,(unsigned long)out->size(),
   long(dns*1000),long(tcp*1000),long(tls*1000),long(first*1000),long(total*1000),connections,duplicate?1:0);
 int w=0,hgt=0,n=0;
 bool image=rc==CURLE_OK&&status==200&&!out->empty()&&stbi_info_from_memory(out->data(),(int)out->size(),&w,&hgt,&n);
 bool ok=image&&m3::policy::ValidPageSource(w,hgt);
 if(!ok){
  char signature[25]={};
  for(size_t i=0;i<std::min<size_t>(12,out->size());++i)snprintf(signature+2*i,3,"%02x",(unsigned)(*out)[i]);
  audit19::httpf("page19 open_id=%llu url_id=%08x curl=%d status=%ld bytes=%lu reason=%s w=%d h=%d sig=%s source=network\n",
    (unsigned long long)audit19::currentId(),urlId,(int)rc,status,(unsigned long)out->size(),
    rc==CURLE_ABORTED_BY_CALLBACK?"cancel":rc!=CURLE_OK?"transfer":status!=200?"http":image?"dimensions":"format",w,hgt,signature);
  {Guard guard(&service().lock);transferSeen19.erase(urlId);}
  std::vector<unsigned char>().swap(*out);
 }
 else {
  bool genOk=false;
  size_t cachedTotal=0;int cachedPages=0;
  {Guard guard(&service().lock);if(gen==generation){genOk=true;StoreCacheLocked(entry.path,*out);cachedTotal=cacheBytes;cachedPages=(int)cache.size();}}
  if(!genOk){
   audit19::httpf("page19 open_id=%llu url_id=%08x status=%ld curl=%d bytes=%lu reason=generation source=network\n",
     (unsigned long long)audit19::currentId(),urlId,status,(int)rc,(unsigned long)out->size());
   {Guard guard(&service().lock);transferSeen19.erase(urlId);}
   out->clear();return false;
  }
  audit19::httpf("cache19 open_id=%llu url_id=%08x result=store bytes=%lu cache_bytes=%lu cache_pages=%d\n",(unsigned long long)audit19::currentId(),urlId,(unsigned long)out->size(),(unsigned long)cachedTotal,cachedPages);
 }
 return ok;
}
bool Prime15(const std::string &chapter,const std::string &url,const std::string &data){
 if(data.empty()||data.size()>3u*1024u*1024u||url.compare(0,8,"https://")!=0)return false;
 int w=0,h=0,n=0;
 if(!stbi_info_from_memory(reinterpret_cast<const unsigned char*>(data.data()),(int)data.size(),&w,&h,&n)
    ||!m3::policy::ValidPageSource(w,h))return false;
 Guard guard(&service().lock);
 if(chapter!=referer||std::find(pages.begin(),pages.end(),url)==pages.end())return false;
 for(const auto &item:cache)if(item.url==url)return true;
 if(cacheBytes+data.size()>budget || cache.size()>=maxPages){
  audit19::httpf("cache19 open_id=%llu url_id=%08x result=prime_rejected bytes=%lu reason=%s cache_bytes=%lu cache_pages=%d\n",
    (unsigned long long)audit19::currentId(),UrlHash(url),(unsigned long)data.size(),
    cache.size()>=maxPages?"pages":"budget",(unsigned long)cacheBytes,(int)cache.size());
  return false;
 }
 cache.push_front(Cached{url,std::vector<unsigned char>(data.begin(),data.end())});
 cacheBytes+=data.size();return true;
}
bool CachedPage(const CbzPageEntry &entry){
 Guard guard(&service().lock);for(const auto &c:cache)if(c.url==entry.path)return true;return false;
}
}
