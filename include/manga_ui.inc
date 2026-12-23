// Adapted from Ani3DS src/gui.c e037ae1 (GPLv3), 2026-12-19.
// Software BGR framebuffer, manga-specific actions and black theme.

map<string,Pixels> art;
map<string,string> images,synopsis,owners;
List visible,feed,feedK;
string query;
int tab=0;
string idof(string u){
 unsigned h=2166136261u;for(unsigned char c:u)h=(h^c)*16777619u;
 return to_string(h);
}
string thumb(string u){return paths::GetCacheBaseDir()+"/m"+idof(u)+".rgb";}
bool remember(string file,string u){owners[file]=u;return save("ref"+idof(file),{u});}
string owner(string s){
 if(starts(s,"https://"))return s;
 if(!owners.count(s)){auto v=load("ref"+idof(s));owners[s]=v.empty()?s:v.front();}
 return owners[s];
}
string titleOf(string s){
 string t=pretty(last(s));
 if(starts(s,K+"/"))t=t.substr(0,t.rfind('.'));
 if(t.size()>4&&t.substr(t.size()-4)==".cbz")t.resize(t.size()-4);
 for(size_t i=0;i<t.size();i++)if(!i||t[i-1]==' ')t[i]=toupper((unsigned char)t[i]);
 return t;
}
bool equalsCI(const string&a,const string&b){
 if(a.size()!=b.size())return false;
 for(size_t i=0;i<a.size();i++)if(!asciiIeq(a[i],b[i]))return false;
 return true;
}
size_t findTagCI(const string&html,const string&name,size_t from){
 for(size_t i=from;i<html.size();i++){
  if(html[i]!='<'||!startsI(html,i+1,name))continue;
  const size_t after=i+1+name.size();
  if(after>=html.size()||htmlSpace(html[after])||html[after]=='>'||html[after]=='/')return i;
 }
 return string::npos;
}
string meta(const string&html,string key){
 size_t i=findTagCI(html,"meta",0);
 while(i!=string::npos){
  auto e=tagEnd(html,i);if(e==string::npos)break;
  string tag=html.substr(i,e-i);i=findTagCI(html,"meta",e+1);
  if(!equalsCI(attr(tag,"property"),key)&&!equalsCI(attr(tag,"name"),key))continue;
  string s=attr(tag,"content");
  const bool urlKey=key=="og:image"||key=="og:image:secure_url"||key=="twitter:image"||key=="twitter:image:src";
  if(urlKey)return s.size()<=2048?s:"";
  return s.size()>320?s.substr(0,320):s;
 }
 return "";
}
string trimCopy(string s){
 size_t a=0,b=s.size();
 while(a<b&&htmlSpace(s[a]))a++;
 while(b>a&&htmlSpace(s[b-1]))b--;
 return s.substr(a,b-a);
}
string coverUrl(string url,const string&b){
 url=trimCopy(url);
 if(url.empty()||url.size()>2048)return "";
 if(url.find_first_of("\r\n\t ")==string::npos?false:true)return "";
 const string lower=[&](){string v=url.substr(0,min<size_t>(url.size(),16));for(char&c:v)c=tolower((unsigned char)c);return v;}();
 if(starts(lower,"data:")||starts(lower,"javascript:")||starts(lower,"mailto:")||url[0]=='#')return "";
 if(starts(url,"//"))url="https:"+url;
 else if(url[0]=='/')url=b+url;
 else if(starts(url,"http://"))url="https://"+url.substr(7);
 else if(!starts(url,"https://")){
  while(starts(url,"./"))url=url.substr(2);
  if(url.empty()||url[0]=='/'||url[0]=='?')return "";
  url=b+"/"+url;
 }
 if(!starts(url,"https://")||url.size()>2048)return "";
 if(url.find_first_of("\r\n\t ")==string::npos?false:true)return "";
 return url;
}
string extractCoverUrl(const string&html,const string&b){
 for(auto key:{"og:image","og:image:secure_url","twitter:image","twitter:image:src"}){
  string u=coverUrl(meta(html,key),b);
  if(!u.empty())return u;
 }
 size_t i=findTagCI(html,"link",0);
 while(i!=string::npos){
  auto e=tagEnd(html,i);if(e==string::npos)break;
  string tag=html.substr(i,e-i);i=findTagCI(html,"link",e+1);
  string rel=attr(tag,"rel");
  for(char&c:rel)c=tolower((unsigned char)c);
  if(rel.find("image_src")==string::npos)continue;
  string u=coverUrl(attr(tag,"href"),b);
  if(!u.empty())return u;
 }
 return "";
}
string srcsetUrl(const string&v){
 const size_t end=v.find(',');
 size_t space=v.find_first_of(" \t\r\n");
 size_t cut=min(end,space);
 return v.substr(0,cut);
}
string firstImageUrl(const string&block,const string&b){
 size_t i=0;
 while(i<block.size()){
  size_t tagPos=block.find('<',i);if(tagPos==string::npos)break;
  size_t namePos=tagPos+1;
  bool img=startsI(block,namePos,"img")||startsI(block,namePos,"source");
  if(!img){i=tagPos+1;continue;}
  size_t end=tagEnd(block,tagPos);if(end==string::npos)break;
  string tag=block.substr(tagPos,end-tagPos);i=end+1;
  string u;
  for(auto key:{"data-src","data-lazy-src","data-original","data-echo","data-url","data-bg","src"}){
   u=coverUrl(attr(tag,key),b);if(!u.empty())break;
  }
  if(u.empty()){
   string set=attr(tag,"data-srcset");if(set.empty())set=attr(tag,"srcset");
   if(!set.empty())u=coverUrl(srcsetUrl(set),b);
  }
  if(!u.empty())return u;
 }
 return "";
}
void discover(const string&html,const string&b){
 // Inspect actual anchor attributes, including spaced "=" and repeated
 // title/image links. Never borrow the preceding card's artwork.
 size_t pos=0;
 while((pos=findTagCI(html,"a",pos))!=string::npos){
  size_t end=tagEnd(html,pos);
  if(end==string::npos)break;
  string u=attr(html.substr(pos,end-pos),"href");
  pos=end+1;
  if(starts(u,"/"))u=b+u;
  if(!u.empty() && u.back()=='/')u.pop_back();
  if(!series(u,b))continue;
  size_t limit=min(html.size(),pos+4096);
  string block=html.substr(pos,limit-pos);
  size_t close=block.find("</a");
  size_t next=findTagCI(block,"a",0);
  string url=firstImageUrl(block.substr(0,min(close,next)),b);
  if(!url.empty())images[u]=url;
 }
}
bool writeThumbAtomic(const string&file,const Pixels&pix){
 string tmp=file+".tmp",bak=file+".bak";
 remove(tmp.c_str());
 FILE*f=fopen(tmp.c_str(),"wb");
 if(!f)return false;
 bool ok=fwrite(pix.data(),1,pix.size(),f)==pix.size()&&fflush(f)==0;
 if(fclose(f)!=0)ok=false;
 if(!ok){remove(tmp.c_str());return false;}
 remove(bak.c_str());
 bool had=rename(file.c_str(),bak.c_str())==0;
 if(rename(tmp.c_str(),file.c_str())!=0){
  if(had)rename(bak.c_str(),file.c_str());
  remove(tmp.c_str());return false;
 }
 if(had)remove(bak.c_str());
 return true;
}
map<string,u64> ages,missing;
u64 sequence=0;
string trace;
void metric(const char *event,const string&key,u64 start){
 audit19::coverf("cover_metric open_id=%llu event=%s id=%s ms=%llu\n",
   (unsigned long long)audit19::currentId(),event?event:"none",idof(key).c_str(),
   (unsigned long long)(osGetTime()-start));
}
void flushMetrics(){audit19::flushCovers();}
void trimArt(size_t limit){
 while(art.size()>limit){
  auto victim=art.end();
  for(auto i=art.begin();i!=art.end();++i)
   if(find(visible.begin(),visible.end(),i->first)==visible.end() &&
      (victim==art.end()||ages[i->first]<ages[victim->first]))victim=i;
  if(victim==art.end())victim=art.begin();
  ages.erase(victim->first);art.erase(victim);
 }
}
void makeRoomForArt(const string&u){
 if(!art.count(u))trimArt(policy::kMaxReaderArt-1);
 ages[u]=++sequence;missing.erase(u);
}
map<string,Pixels> pendingWrites;
void flushOne(){
 if(pendingWrites.empty())return;
 auto it=pendingWrites.begin();u64 t=osGetTime();
 bool ok=writeThumbAtomic(thumb(it->first),it->second);
 metric(ok?"write":"write_failed",it->first,t);
 pendingWrites.erase(it);
}
bool installCover(const string &u,Pixels &pix){
 if(pix.size()!=policy::kThumbBytes)return false;
 if(pendingWrites.size()>=12)pendingWrites.erase(pendingWrites.begin());
 pendingWrites[u]=pix;
 makeRoomForArt(u);art[u]=move(pix);return true;
}
bool decodeCover(string u,const string&bytes){
 Pixels pix;
 return makeThumbnail(bytes,pix) && installCover(u,pix);
}
void cacheRead(string u){
 if(art.count(u)){ages[u]=++sequence;return;}
 u64 t=osGetTime();
 if(missing.count(u)&&missing[u]>t)return;
 FILE*f=fopen(thumb(u).c_str(),"rb");
 if(!f){if(missing.size()>128)missing.clear();missing[u]=t+2000;return;}
 Pixels v(policy::kThumbBytes);
 bool ok=fread(v.data(),1,v.size(),f)==v.size()&&fgetc(f)==EOF;
 fclose(f);
 if(!ok){remove(thumb(u).c_str());return;}
 makeRoomForArt(u);art[u]=move(v);metric("disk",u,t);
}
const Pixels& artFor(const string&u){
 static const Pixels none;
 auto i=art.find(u);return i==art.end()?none:i->second;
}
// The map and metrics stay on the menu thread. Only the detached pixel
// buffer below is accessed by the writer until its release publication.
struct ThumbWriter13 {
#ifdef __3DS__
 Thread thread=nullptr;
 LightEvent wake;
 atomic<int> phase{0};
 string file,key;
 Pixels pixels;
 bool ok=false;
 u64 start=0;
 static void run(void *ptr){
  auto &w=*static_cast<ThumbWriter13*>(ptr);
  for(;;){
   LightEvent_Wait(&w.wake);LightEvent_Clear(&w.wake);
   int action=w.phase.load(memory_order_acquire);
   if(action==3)return;
   if(action!=1)continue;
   w.ok=writeThumbAtomic(w.file,w.pixels);
   w.phase.store(2,memory_order_release);
  }
 }
 bool collect(bool wait){
  while(phase.load(memory_order_acquire)==1){
   if(!wait)return false;
   svcSleepThread(1000000);
  }
  if(phase.load()==2){
   metric(ok?"write":"write_failed",key,start);
   phase.store(0);
  }
  return true;
 }
 ~ThumbWriter13(){
  if(!thread)return;
  collect(true);phase.store(3);LightEvent_Signal(&wake);
  while(threadJoin(thread,UINT64_MAX)!=0)svcSleepThread(1000000);
  threadFree(thread);
 }
#endif
 void pump(bool drain=false){
#ifdef __3DS__
  if(!collect(drain))return;
  if(!drain&&!pendingWrites.empty()){
   if(!thread){
    LightEvent_Init(&wake,RESET_STICKY);
    thread=threadCreate(run,this,65536,0x33,-2,false);
   }
   if(thread){
    auto it=pendingWrites.begin();key=it->first;file=thumb(key);
    pixels=move(it->second);pendingWrites.erase(it);
    start=osGetTime();phase.store(1,memory_order_release);LightEvent_Signal(&wake);return;
   }
  }
#endif
  do{flushOne();}while(drain&&!pendingWrites.empty());
 }
};
struct Decoder12{
 Pixels decoded;
 string bytes;
#ifdef __3DS__
 Thread job=nullptr;
 LightEvent wake;
 atomic<int> state{0}; // idle, queued, published, shutdown
 static void run(void *self){
  Decoder12 &d=*static_cast<Decoder12*>(self);
  for(;;){
   LightEvent_Wait(&d.wake);LightEvent_Clear(&d.wake);
   int action=d.state.load(memory_order_acquire);
   if(action==3)return;
   if(action!=1)continue;
   makeThumbnail(d.bytes,d.decoded);
   d.state.store(2,memory_order_release);
  }
 }
 bool start(string&src){
  if(!job){
   LightEvent_Init(&wake,RESET_STICKY);
   job=threadCreate(run,this,384u*1024u,0x31,-2,false);
  }
  if(!job)return false;
  bytes.swap(src);decoded.clear();
  state.store(1,memory_order_release);LightEvent_Signal(&wake);return true;
 }
 bool done(bool wait){
  while(state.load(memory_order_acquire)!=2){
   if(!wait)return false;
   svcSleepThread(1000000);
  }
  state.store(0,memory_order_release);return true;
 }
 ~Decoder12(){
  if(!job)return;
  state.store(3,memory_order_release);LightEvent_Signal(&wake);
  while(threadJoin(job,UINT64_MAX)!=0)svcSleepThread(1000000);
  threadFree(job);
 }
#endif
};
size_t receiveCover(char*ptr,size_t size,size_t n,void*data){
 string &s=*static_cast<string*>(data);
 if(!policy::WithinResponseLimit(s,size,n,policy::kMaxCoverBytes))return 0;
 s.append(ptr,size*n);return size*n;
}
struct CoverRetry12 {
 set<string> refreshed,dnsRetried;
 map<string,u64> retryAfter;
};
struct Loader{
 CoverRetry12 &retry;
 explicit Loader(CoverRetry12& shared):retry(shared){}
 CURLM*m=nullptr;CURL*h=nullptr;string data,key;bool metadata=false;set<string> attempted;
 Decoder12 *worker=nullptr;
 bool decoding=false,queued=false;
 u64 started=0;
 bool finish(bool wait){
#ifdef __3DS__
  if(decoding && worker->done(wait)){
   decoding=false;worker->bytes.swap(data);
   metric("decode",key,started);
   if(installCover(key,worker->decoded)){attempted.erase(key);return true;}
   return decodeFailed();
  }
#endif
  return false;
 }
 void clear(){
  finish(true);
  if(queued){queued=false;attempted.erase(key);}
  if(h){attempted.erase(key);curl_multi_remove_handle(m,h);curl_easy_cleanup(h);h=nullptr;}}
 ~Loader(){clear();if(m)curl_multi_cleanup(m);}
 bool tick(Network&net,bool home,bool homeK,const string&other,const string&third,bool busy){
  if(decoding)return finish(false);
  if(queued)return dispatch(busy);
  if(!h){
   key="";metadata=false;
   for(auto&u:visible)if(u!=other&&u!=third&&artFor(u).empty()&&images.count(u)&&!attempted.count(u)&&retry.retryAfter[u]<=osGetTime()){key=u;break;}
   if(key.empty() && tab!=3)for(const auto &u:visible){
    if(u!=other&&u!=third&&artFor(u).empty() && series(u,base(u)) && !images.count(u) &&
       !attempted.count(u) && retry.retryAfter[u]<=osGetTime()){
     key=u;metadata=true;break;
    }
   }
   if(key.empty()&&home&&!attempted.count("@")&&retry.retryAfter["@"]<=osGetTime())key="@";
   if(key.empty()&&homeK&&!attempted.count("@K")&&retry.retryAfter["@K"]<=osGetTime())key="@K";
   if(key.empty()||key==other||key==third)return false;
   started=osGetTime();
   attempted.insert(key);if(!net.init()){attempted.erase(key);retry.retryAfter[key]=osGetTime()+30000;return false;}
   if(!m)m=curl_multi_init();
   if(!m){attempted.erase(key);return false;}
   h=curl_easy_duphandle(net.h);if(!h){attempted.erase(key);return false;}data.clear();
   curl_easy_setopt(h,CURLOPT_URL,key=="@"?P.c_str():key=="@K"?K.c_str():metadata?key.c_str():images[key].c_str());
   curl_easy_setopt(h,CURLOPT_REFERER,key=="@"?P.c_str():key=="@K"?K.c_str():key.c_str());
   curl_easy_setopt(h,CURLOPT_WRITEFUNCTION,receiveCover);
   curl_easy_setopt(h,CURLOPT_WRITEDATA,&data);
   curl_easy_setopt(h,CURLOPT_NOPROGRESS,1L);
   curl_easy_setopt(h,CURLOPT_CONNECTTIMEOUT,8L);
   curl_easy_setopt(h,CURLOPT_TIMEOUT,12L);
   curl_easy_setopt(h,CURLOPT_NOSIGNAL,1L);
   curl_easy_setopt(h,CURLOPT_MAXFILESIZE,2097152L);
   if(curl_multi_add_handle(m,h)!=CURLM_OK){clear();return false;}
  }
  int running=0;curl_multi_perform(m,&running);if(running)return false;
  int pending;auto msg=curl_multi_info_read(m,&pending);long status=0;curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&status);
  bool ok=msg&&msg->data.result==CURLE_OK&&status==200;
  if(!ok){audit19::coverf("cover_http open_id=%llu kind=%s id=%s curl=%d status=%ld bytes=%lu\n",(unsigned long long)audit19::currentId(),metadata?"detail":key[0]=='@'?"feed":"image",idof(key).c_str(),msg?(int)msg->data.result:-1,status,(unsigned long)data.size());}
  metric(ok?"http":"http_error",key,started);
  const bool dnsFailure=msg && msg->data.result==CURLE_COULDNT_RESOLVE_HOST;
  clear();
  if(dnsFailure && retry.dnsRetried.insert(key).second){
   retry.retryAfter[key]=osGetTime()+1500;
   return false;
  }
  if(ok)retry.dnsRetried.erase(key);
  if(!ok){
   if(!metadata && key[0]!='@' && retry.refreshed.insert(key).second){
    images.erase(key);retry.retryAfter[key]=osGetTime()+1000;
   }else retry.retryAfter[key]=osGetTime()+30000;
   return false;
  }
  if(metadata){
   retry.refreshed.insert(key);
   string image=extractCoverUrl(data,base(key));
   if(image.empty()){
    discover(data,base(key));
    if(!images.count(key))retry.retryAfter[key]=osGetTime()+60000;
   }else images[key]=image;
   return false;
  }
  attempted.insert(key);
  if(key=="@"){discover(data,P);auto incoming=links(data,P);if(incoming.empty())return false;feed=move(incoming);if(feed.size()>24)feed.resize(24);if(!feed.empty())save("feedP",feed);return true;}
  if(key=="@K"){discover(data,K);auto incoming=links(data,K);if(incoming.empty())return false;feedK=move(incoming);if(feedK.size()>24)feedK.resize(24);if(!feedK.empty())save("feedK",feedK);return true;}
  queued=true;
  return dispatch(busy);
 }
 bool dispatch(bool busy){
  if(busy)return false;
  queued=false;started=osGetTime();
#ifdef __3DS__
  if(worker->start(data)){decoding=true;return false;}
  // Avoid running AV1 on the smaller UI stack.
  if(data.size()>=8 && data.compare(4,4,"ftyp")==0)return decodeFailed();
#endif
  if(decodeCover(key,data)){attempted.erase(key);return true;}
  return decodeFailed();
 }
 bool decodeFailed(){
  attempted.erase(key);
  char sig[25]={};
  for(size_t i=0;i<min(size_t(12),data.size());++i)snprintf(sig+2*i,3,"%02x",(unsigned char)data[i]);
  audit19::coverf("cover_decode open_id=%llu id=%s bytes=%lu signature=%s\n",
    (unsigned long long)audit19::currentId(),idof(key).c_str(),(unsigned long)data.size(),sig);
  if(data.empty())audit19::memory("cover_decode_failure",-1,"empty",0,-1);
  if(retry.refreshed.insert(key).second){images.erase(key);retry.retryAfter[key]=osGetTime()+1000;}
  else retry.retryAfter[key]=osGetTime()+60000;
  return false;
 }
};
struct Covers12{
 Decoder12 worker;
 CoverRetry12 retries;
 ThumbWriter13 writer;
 Loader a,b,c;
 bool freshP=false,freshK=false;
 List previous;u64 since=0;int lastReady=-1;
 void painted(){
  if(visible!=previous){previous=visible;since=osGetTime();lastReady=-1;}
  if(visible.empty())return;
  set<string> keys(visible.begin(),visible.end());int ready=0;
  for(auto &k:keys)if(!artFor(k).empty())++ready;
  if(ready!=lastReady){
   metric(("visible_"+to_string(ready)+"_of_"+to_string(keys.size())).c_str(),visible.front(),since);
   lastReady=ready;
  }
 }
 Covers12():a(retries),b(retries),c(retries){a.worker=b.worker=c.worker=&worker;}
 void clear(){a.clear();b.clear();c.clear();writer.pump(true);flushMetrics();}
 ~Covers12(){clear();}
 bool tick(Network&net,bool home,bool katana){
  writer.pump();
  auto active=[](const Loader&l){return l.h||l.queued||l.decoding?l.key:string();};
  bool changed=a.tick(net,home&&!freshP,false,active(b),active(c),b.decoding||c.decoding);
  if(a.attempted.count("@")&&!a.h)freshP=true;
  changed|=b.tick(net,false,katana&&!freshK,active(a),active(c),a.decoding||c.decoding);
  if(b.attempted.count("@K")&&!b.h)freshK=true;
  if(!active(c).empty()||visible.size()>=3)
   changed|=c.tick(net,false,false,active(a),active(b),a.decoding||b.decoding);
  return changed;
 }
};
bool recoverLocalCover(const string &file){
 string u=owner(file);cacheRead(u);if(!artFor(u).empty())return false;
 std::vector<CbzPageEntry> entries;std::vector<unsigned char> bytes;
 string full=paths::GetBookDir()+"/"+file;
 if(!IndexCbzArchiveEntries(full,&entries)||entries.empty()||!ReadCbzArchiveEntryBytes(full,entries.front(),&bytes,policy::kMaxResponseBytes))return false;
 if(bytes.size()<=policy::kMaxCoverBytes && (bytes.size()<8 || memcmp(bytes.data()+4,"ftyp",4)) && decodeCover(u,string(bytes.begin(),bytes.end())))return true;
 CbzDecodedPage page; CbzBitmap small;
 if(!DecodeCbzPageImage(bytes,0,policy::kThumbWidth,policy::kThumbHeight,&page)||
    !ScaleCbzBitmap(page.source_bitmap,policy::kThumbWidth,policy::kThumbHeight,true,&small))return false;
 Pixels pix(policy::kThumbBytes);
 for(size_t i=0;i<small.pixels.size();++i){unsigned v=small.pixels[i];pix[i*3]=((v>>11)&31)*255/31;pix[i*3+1]=((v>>5)&63)*255/63;pix[i*3+2]=(v&31)*255/31;}
 writeThumbAtomic(thumb(u),pix);makeRoomForArt(u);art[u]=move(pix);return true;
}
void box(Canvas&c,int x,int y,int w,int h,int color,int r=4){
 c.rect(x+r,y,w-2*r,h,color);
 for(int i=0;i<r;i++){int j=(r-i)*(r-i)/(r+1);c.rect(x+i,y+j,1,h-2*j,color);c.rect(x+w-i-1,y+j,1,h-2*j,color);}
}
Progress12 readProgress(const string &file){
 Progress12 p;p.file=file;
 if(file.empty())return p;
 auto v=load("page"+idof(file));
 if(v.size()==3&&v[0]==file){
  long n=strtol(v[1].c_str(),nullptr,10),total=strtol(v[2].c_str(),nullptr,10);
  if(n>=0&&n<total&&total<=65535){p.page=n;p.count=total;}
 }
 return p;
}
map<string,string> localLabels;
map<string,pair<string,Progress12>> progressLabels;
const pair<string,Progress12>& label12(const string &u){
 auto &out=progressLabels[u];if(!out.second.file.empty())return out;
 string file=u;
 if(localLabels.count(u)){file=localLabels.at(u);out.first="SD";}
 else if(starts(u,"https://")){
  auto mark=load("resume"+idof(u));
  if(mark.size()>=2&&mark[0]==u){
   file="Online - "+mark[1];
   if(mark.size()>2)out.first="Cap. "+num(mark[2]).substr(0,12);
  }else{out.second.file=u;return out;}
 }
 out.second=readProgress(file);
 if(out.second.page>=0)out.first+="  Pag. "+to_string(out.second.page+1)+"/"+to_string(out.second.count);
 return out;
}
void cover(Canvas&c,string s,int x,int y,int w,int h,bool focus=false){
 string u=owner(s);visible.push_back(u);cacheRead(u);const auto&p=artFor(u);
 if(focus)box(c,x-3,y-3,w+6,h+6,red);
 box(c,x,y,w,h,0x202020);
 if(p.empty()){
  c.rect(x,y,w,h,panel);
  for(int j=0;j<h;++j)c.rect(x+w-1-j*w/(h*2),y+j,1+j*w/(h*2),1,0x30271a);
  c.mark(x+6,y+8,min(w/3,20));
  string title=titleOf(u);
  if(w>44)for(int i=0;i<3&&i*7<(int)title.size();i++)
   c.type(x+4,y+h-48+i*14,title.substr(i*7,7),white,ink::small,x+w-2);
  return;
 }
 for(int j=0;j<h&&j+y<240;j++)for(int i=0;i<w;i++){
  int a=(j*130/h*92+i*92/w)*3;
  if(x+i>=0&&x+i<c.w&&y+j>=0){u8*d=c.p+3*((x+i)*240+239-y-j);d[0]=p[a+2];d[1]=p[a+1];d[2]=p[a];}
 } 
 const auto &progress=label12(s).second;
 if(progress.count>0){c.rect(x,y+h-3,w,3,0x151515);c.rect(x,y+h-3,max(1,w*(progress.page+1)/progress.count),3,red);}
}
List tabs={"Inicio","Buscar","Historial","SD","Ajustes"};
void bar(Canvas&b){
 b.rect(0,0,320,29,0x101015);
 b.label(3,10,"L",muted);b.label(309,10,"R",muted);
 for(int i=0;i<5;i++){
  int cx=41+i*59;
  if(i==tab){box(b,cx-27,3,54,22,0x3a3018,6);b.rect(cx-12,26,24,2,red);}
  b.label(cx-Canvas::width(tr(tabs[i]))/2,10,tr(tabs[i]),i==tab?white:muted);
 }
}
void lines(Canvas&c,int x,int y,string text,const ink::Font &font,int width,int count,int step,int color){
 for(int i=0;i<count && !text.empty();i++){
  size_t end=0,space=0;int used=0;
  while(end<text.size()){
   used+=Canvas::width(text.substr(end,1),font);
   if(used>width)break;
   if(text[end]==' ')space=end;
   end++;
  }
  if(end<text.size() && space>0)end=space;
  if(!end)break;
  c.type(x,y,text.substr(0,end),color,font,x+width);
  text=trimCopy(text.substr(end));y+=step;
 }
}
void info(string s,string note,string help,string help2=""){
 note=tr(note);help=tr(help);
 Canvas t(GFX_TOP);t.rect(0,0,400,240,bg);
 string u=owner(s);
 for(int y=27;y<211;y++){
  int x=294-y/3;
  t.rect(x,y,126,1,0x19150a);t.rect(x+131,y,5,1,0x634b18);
  if(y%5==0)for(int a=x+5;a<x+125;a+=5)t.pixel(a,y,0x93742b);
 }
 if(!s.empty()){
  cacheRead(u);const auto&p=artFor(u);
  if(!p.empty())for(int y=28;y<211;y+=2)for(int x=0;x<390;x+=2){
    int a=3*((y*80/240+22)*92+x*92/400);
    int color=(p[a]<<16)|(p[a+1]<<8)|p[a+2];
    for(int i=0;i<2;i++)for(int j=0;j<2;j++)t.pixel(x+i,y+j,color,(390-x)/6);
  }
  t.rect(18,40,114,162,0x634b18);
  cover(t,u,13,35,114,162);
  string source=starts(u,"https")?base(u)==K?"MangaKatana":"MangaPill":tr("En la consola");
  t.rect(147,41,3,11,red);t.type(155,38,source,white,ink::small);
  lines(t,146,59,titleOf(u),ink::large,240,3,23,white);
  box(t,147,135,min(236,Canvas::width(note)+16),20,0x493a18,5);
  t.type(154,137,note,white,ink::small,379);
  string desc=label12(s).first;
  if(desc.empty())desc=synopsis[u];
  if(desc.empty())desc=s==u?"":s;
  lines(t,147,164,desc,ink::small,237,3,14,muted);
 }else{
  t.mark(18,62,42);
  t.type(17,109,"LION'S",white,ink::logo);
  t.type(17+Canvas::width("LION'S ",ink::logo),109,"DEN",red,ink::logo);
  t.type(19,157,note,muted,ink::small);
 }
 t.rect(0,26,400,1,0x292831);strip.draw(t);
 t.rect(0,212,400,28,0x111116);
 t.type(12,help2.empty()?219:213,help,white,ink::small,386);
 if(!help2.empty())t.type(12,226,tr(help2),red,ink::small,386);
}
void present(){gfxFlushBuffers();gfxSwapBuffers();}
void gridPredict18(const string &,const string &,bool);
void gridCancel18();
bool gridBusy19();
int chapterView(string parent,const List&chapters,int&pos,Network &net){
 Covers12 covers;
 const List downloaded=local();
 int count=chapters.size(),lastPos=-1;List saved=load("saved");
 bool fav=find(saved.begin(),saved.end(),parent)!=saved.end();
 while(aptMainLoop()){
  int start=pos/30*30;
  if(strip.update())lastPos=-1;
  if(pos!=lastPos){
   visible.clear();info(parent,"Cap. "+num(chapters[pos]),"L/R 30   X Guardar serie   START Salir");
   Canvas b(GFX_BOTTOM);b.rect(0,0,320,240,0);b.rect(0,0,320,30,panel);b.label(9,11,"<",red);
   b.label(32,11,titleOf(parent).substr(0,24));b.label(240,11,tr(fav?"Guardada":"+ Guardar"),red);
   b.label(10,40,tr("Capitulos")+"   "+to_string(start+1)+" - "+to_string(min(start+30,count))+" / "+to_string(count),muted);
   for(int i=start;i<min(start+30,count);i++){
    int x=9+i%6*51,y=56+(i-start)/6*30;box(b,x,y,46,26,i==pos?red:panel);
    string n=num(chapters[i]).substr(0,5);b.label(x+22-Canvas::width(n)/2,y+9,n,i==pos?bg:white);
    if(binary_search(downloaded.begin(),downloaded.end(),filename(parent,chapters[i])))b.rect(x+39,y+3,4,4,0x55db99);
   }
   box(b,9,210,145,26,red);b.label(48,219,tr("A  Leer"),bg);
   box(b,165,210,146,26,red);b.label(182,219,tr("Y  Descargar"),bg);present(); lastPos=pos;
  }
  gspWaitForVBlank();hidScanInput();u32 k=hidKeysDown(),r=k|hidKeysDownRepeat();
  if(k&KEY_START){gridCancel18();stop=true;return -1;}if(k&KEY_B){gridCancel18();return -1;}if(k&KEY_X){gridCancel18();return -2;}if(k&KEY_Y){gridCancel18();return -3;}if(k&KEY_A){audit19::begin("grid");return pos;}
  if(k&KEY_TOUCH){touchPosition t;hidTouchRead(&t);int x=t.px,y=t.py;
   if(y<30&&x<40){gridCancel18();return -1;}
   if(y<30&&x>=230){gridCancel18();return -2;}
   if(y>=210){if(x>=160){gridCancel18();return -3;}audit19::begin("grid");return pos;}
   if(y>=56&&y<206&&x>=9&&x<315){int n=start+(y-56)/30*6+(x-9)/51;if(n==pos){audit19::begin("grid");return pos;}if(n<count)pos=n;}
  }
  pos=max(0,min(count-1,pos+!!(r&KEY_RIGHT)-!!(r&KEY_LEFT)+6*(!!(r&KEY_DOWN)-!!(r&KEY_UP))+30*(!!(r&KEY_R)-!!(r&KEY_L))));
  gridPredict18(parent,chapters[pos],binary_search(downloaded.begin(),downloaded.end(),filename(parent,chapters[pos])));
  if(!gridBusy19()&&covers.tick(net,false,false))lastPos=-1;
 }
 stop=true;return -1;
}
