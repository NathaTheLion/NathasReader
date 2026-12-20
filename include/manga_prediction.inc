// Main-thread chapter navigation. Only the matching series can supply a neighbor.
string autoTarget15,legacyParent15;
inline int direction16(int page,int count){
 if(page<0||page>=count)return 0;
 return count-1-page<=5?1:page<3?-1:0;
}
struct Adjacent15 {
 Network net;
 CURLM *multi=nullptr;
 CURL *handle=nullptr;
 string active,body,attempt,prepared,imageUrl;
 map<string,string> images16;
 size_t cursor=0;
 bool reverse=false;
 uint32_t transferId=0;
 u64 started=0;
 static size_t receive16(char *ptr,size_t size,size_t n,void *opaque){
  auto &self=*static_cast<Adjacent15*>(opaque);
  size_t remaining=6u*1024u*1024u;
  for(const auto &item:self.images16)remaining-=item.second.size();
  if(!policy::WithinResponseLimit(self.body,size,n,min(remaining,size_t(3u*1024u*1024u))))return 0;
  self.body.append(ptr,size*n);return size*n;
 }
 string candidate()const{
  if(cursor>=urls.size()||cursor>=(reverse?2u:3u))return "";
  return urls[reverse?urls.size()-1-cursor:cursor];
 }
 void schedule(){
  if(handle||prepared.empty())return;
  string next=candidate();if(next.empty())return;
  ++cursor;imageUrl=next;start(next,true);
 }
 List urls;
 u64 stamp=0;
 int lastPage=-1;
 void cancelRequest(bool completed=false){
  if(handle){if(!completed)audit19::prediction("request_drop",-1,audit19::urlId(active),"detached",-1,-1,osGetTime()-started,transferId);curl_multi_remove_handle(multi,handle);curl_easy_cleanup(handle);handle=nullptr;}
  active.clear();string().swap(body);
 }
 void clear(bool keepPool=false){
  cancelRequest();if(!keepPool&&multi){curl_multi_cleanup(multi);multi=nullptr;}
  if(!keepPool&&net.h){curl_easy_cleanup(net.h);net.h=nullptr;}
  imageUrl.clear();images16.clear();cursor=0;attempt.clear();prepared.clear();urls.clear();lastPage=-1;
 }
 ~Adjacent15(){clear();}
 void start(const string &url,bool image=false){
  if(url.empty()||handle||url==attempt||url==prepared)return;
  attempt=url;
  if(!net.init())return;
  if(!multi){multi=curl_multi_init();if(multi)curl_multi_setopt(multi,CURLMOPT_MAXCONNECTS,3L);}
  if(!multi)return;
  handle=curl_easy_duphandle(net.h);if(!handle)return;
  active=url;started=osGetTime();body.clear();
  transferId=audit19::nextTransfer();
  audit19::prediction("request",-1,audit19::urlId(url),image?"image":"index",-1,-1,0,transferId);
  curl_easy_setopt(handle,CURLOPT_URL,url.c_str());
  curl_easy_setopt(handle,CURLOPT_WRITEDATA,&body);
  if(image){
   curl_easy_setopt(handle,CURLOPT_REFERER,prepared.c_str());
   curl_easy_setopt(handle,CURLOPT_WRITEFUNCTION,receive16);
   curl_easy_setopt(handle,CURLOPT_WRITEDATA,this);
  }
  curl_easy_setopt(handle,CURLOPT_NOPROGRESS,1L);
  curl_easy_setopt(handle,CURLOPT_TIMEOUT,image?16L:10L);
  if(curl_multi_add_handle(multi,handle)!=CURLM_OK)cancelRequest();
 }
 bool poll(string &url,string &html){
  if(!handle)return false;
  int running=0;
  if(curl_multi_perform(multi,&running)!=CURLM_OK){cancelRequest();return false;}
  if(running)return false;
  int pending=0;auto msg=curl_multi_info_read(multi,&pending);
  long code=0;curl_easy_getinfo(handle,CURLINFO_RESPONSE_CODE,&code);
  bool ok=msg&&msg->data.result==CURLE_OK&&code==200;
  url=active;
  audit19::prediction("response",-1,audit19::urlId(url),ok?"ok":"failed",(int)code,
    msg?(int)msg->data.result:-1,osGetTime()-started,transferId,("bytes="+to_string(body.size())).c_str());
  metric(ok?"neighbor_ready":"neighbor_failure",url,started);
  if(ok)html.swap(body);
  cancelRequest(true);return true;
 }
};
Adjacent15 adjacent15;

// Main thread only. Keep at most two complete menu predictions. No sockets
// or partial responses are stored here. Entries expire with their original index.
struct MenuPage20 {
 string chapter,image,bytes;
 List urls;
 u64 stamp=0;
 void release(){
  string().swap(chapter);string().swap(image);string().swap(bytes);
  List().swap(urls);stamp=0;
 }
 size_t charge()const{
  size_t n=bytes.capacity()+image.capacity()+chapter.capacity()+urls.capacity()*sizeof(string);
  for(const auto &u:urls)n+=u.capacity();
  return n;
 }
};
struct Prediction17{
 MenuPage20 recent[2];
 static size_t menuCap(){return 3u*1024u*1024u;}
 void forget(){for(auto &slot:recent)slot.release();}
 void park(){
  if(!valid(chapter)||chapter.empty())return;
  auto it=job.images16.find(job.imageUrl);
  if(it==job.images16.end()||it->second.empty())return;
  MenuPage20 next;
  next.chapter=chapter;next.image=job.imageUrl;next.stamp=job.stamp;
  next.urls.swap(job.urls);next.bytes.swap(it->second);
  if(next.charge()>menuCap())return;
  if(recent[0].chapter!=chapter){recent[1].release();recent[1]=move(recent[0]);}
  recent[0].release();
  recent[0]=move(next);
  if(recent[1].chapter==chapter||recent[0].charge()+recent[1].charge()>menuCap())
   recent[1].release();
  audit19::prediction("menu_park",page,audit19::urlId(recent[0].image),"complete");
 }
 bool recover(const string &u,int saved,int count){
  for(auto &slot:recent){
   if(slot.chapter.empty())continue;
   if(osGetTime()-slot.stamp>=90000){slot.release();continue;}
   if(slot.chapter!=u||slot.urls.empty())continue;
   const int wanted=usableBookmark19(saved,count,(int)slot.urls.size())?saved:0;
   if(slot.urls[wanted]!=slot.image)continue;
   job.clear(true);chapter=u;tried=true;page=wanted;total=(int)slot.urls.size();
   job.prepared=u;job.stamp=slot.stamp;job.urls.swap(slot.urls);
   job.imageUrl=slot.image;job.images16[job.imageUrl].swap(slot.bytes);
   slot.release();
   audit19::prediction("menu_hit",page,audit19::urlId(job.imageUrl),"exact");
   return true;
  }
  return false;
 }
 Adjacent15 job;
 string key,chapter;
 int page=0,total=0;
 u64 since=0;
 bool tried=false;
 void reset(bool keepPool=false){job.clear(keepPool);key.clear();chapter.clear();tried=false;page=total=0;}
 void select(const string &u){
  if(key==u)return;
  park();reset(!u.empty());key=u;since=osGetTime();
 }
 void pump(bool warm=true){
  string url,data;
  if(!job.poll(url,data))return;
  if(data.empty()){
   audit19::prediction("empty_response",page,audit19::urlId(url),"empty");
   return;
  }
  accept(url,move(data),warm);
 }
 void accept(const string &url,string data,bool warm){
  if(chapter.empty()||url.empty())return;
  if(url==chapter){
   auto list=pages(move(data),base(chapter));
   if(list.empty()||list.size()>policy::kMaxPages){
    audit19::prediction("index_parse_failed",page,audit19::urlId(url),
                        list.empty()?"no_pages":"too_many_pages");
    return;
   }
   job.prepared=url;job.stamp=osGetTime();job.urls=move(list);
   const int count=(int)job.urls.size();
   if(!usableBookmark19(page,total,count))page=0;
   total=count;
   job.imageUrl=job.urls[page];
   audit19::prediction("index_ready",page,audit19::urlId(url),"ok",200,0,0,
                       0,("pages="+std::to_string(count)).c_str());
   if(warm&&!manga_online::WarmPage(chapter,job.imageUrl))job.start(job.imageUrl,true);
  }else if(url==job.imageUrl&&valid(chapter)){
   job.images16[url].swap(data);
   audit19::prediction("image_ready",page,audit19::urlId(url),"ok",200,0,0,
                       0,("bytes="+std::to_string(job.images16[url].size())).c_str());
  }
 }
 void seed(const string &u,const List &list,u64 stamp){
  job.prepared=u;job.urls=list;job.stamp=stamp;
  const int count=(int)list.size();
  if(!usableBookmark19(page,total,count))page=0;
  total=count;
  if(!list.empty()){
   job.imageUrl=list[page];
   if(!manga_online::WarmPage(u,job.imageUrl))job.start(job.imageUrl,true);
  }
  audit19::prediction("index_seed",page,audit19::urlId(u),"ok",200,0,0,0,
                      ("pages="+std::to_string(count)).c_str());
 }
 bool valid(const string &u)const{
  return u==job.prepared&&!job.urls.empty()&&osGetTime()-job.stamp<90000;
 }
};
Prediction17 prediction17;


void warmGrid19(Prediction17 &,const string &,const string &);
bool gridBusy19(){return prediction17.job.handle!=nullptr;}
void gridPredict18(const string &parent,const string &chapter,bool localCopy){
 auto &p=prediction17;
 p.select(localCopy?"":chapter);
 if(localCopy)return;
 if(!p.tried&&osGetTime()-p.since>=220){
  p.tried=true;p.chapter=chapter;
  warmGrid19(p,parent,chapter);
 }
 if(p.job.handle)p.pump();
}
void gridCancel18(){prediction17.park();prediction17.reset();}
