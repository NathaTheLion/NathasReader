#include "manga_audit19.h"
#include "manga_progress.h"
#include <atomic>
// Manga3DS 0.1.1, AGPL-3.0-or-later. See LICENSES/MANGA-CLI.txt.
#include <3ds.h>
#include <map>
#include <ctime>
#include "stb_image.h"
#include <malloc.h>
#include <curl/curl.h>
#include <minizip/zip.h>
#include <minizip/unzip.h>
#include "lionden_book_catalog.h"
#include "lionden_novels.h"
#include "shared/app_flow_utils.h"
#include <unistd.h>
#include <cstdio>
#include <dirent.h>
#include "shared/path_constants.h"
#include "manga_parse.h"
#include "manga_online.h"
#include "formats/cbz/cbz_archive.h"
#include "formats/cbz/cbz_decode.h"
#include "manga_policy.h"
#include "manga_download_size.h"
#include "lionden_brand.h"
#include "shared/sd_space_query.h"
#include "manga_covers.h"
#include "manga_type.h"
#include "formats/common/pdf_view_utils.h"
#include "shared/battery_utils.h"
extern "C" void lionden_back(void);
namespace m3 {
#include "manga_language.inc"
#include "manga_canvas.inc"
bool stop=false,cancel=false;
string err;
void display(string title,const List&items,int index,string tip,string detail="",int percent=-1){
 Canvas top(GFX_TOP),bot(GFX_BOTTOM);
 top.rect(0,0,400,240,bg);strip.draw(top);
 top.rect(20,54,30,3,red);
 top.label(18,70,tr(title).substr(0,28),white,2);
 if(detail.empty()&&!items.empty())detail=items[index];
 detail=tr(detail);
 size_t offset=0;
 for(int i=0;i<4&&offset<detail.size();i++){
  size_t end=min(offset+44,detail.find('\n',offset));
  top.label(20,118+i*15,detail.substr(offset,end-offset));
  offset=end+(end<detail.size()&&detail[end]=='\n'?1:0);
 }
 if(percent>=0){top.rect(20,186,360,5,panel);top.rect(20,186,360*percent/100,5,red);}
 top.label(20,211,tr(tip),muted);
 bot.rect(0,0,320,240,bg);
 int start=index/8*8;
 for(int i=start;i<min(start+8,(int)items.size());i++){
  int y=8+(i-start)*25;
  bot.rect(8,y,304,23,index==i?red:panel);
  bot.label(16,y+8,(index==i?"> ":"  ")+tr(items[i]).substr(0,34),index==i?bg:white);
 }
 bot.label(11,220,tr(items.empty()?"B  Cancelar":"A  Elegir    B  Atras"),muted);
 if(!items.empty())bot.label(221,220,to_string(index+1)+"/"+to_string(items.size()),white);
 gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
}
int pick(string title,const List&items,int&pos,string tip="",string detail="",u32 extra=0){
 if(items.empty())return -1;
 pos=min(max(0,pos),(int)items.size()-1);
 bool dirty=true;
 while(aptMainLoop()){
  if(dirty)display(title,items,pos,tip,(title=="Capitulos"||starts(title,"Chapters "))?detail+"   /   "+items[pos]:detail);
  else gspWaitForVBlank();
  hidScanInput();u32 k=hidKeysDown(),r=hidKeysDownRepeat()|k;
  if(k&KEY_START){stop=true;return -1;}
  if(k&KEY_B)return -1;
  if(k&KEY_A)return pos;
  if(k&extra)return -2;
  if(k&KEY_TOUCH){touchPosition t;hidTouchRead(&t);
   if(t.py>=8&&t.py<208){int n=pos/8*8+(t.py-8)/25;if(n<(int)items.size()){pos=n;return n;}}}
  int prev=pos;
  pos+=((r&KEY_DOWN)?1:0)-((r&KEY_UP)?1:0)+((r&KEY_RIGHT)?8:0)-((r&KEY_LEFT)?8:0)+((r&KEY_R)?50:0)-((r&KEY_L)?50:0);
  pos=max(0,min(pos,(int)items.size()-1));dirty=pos!=prev;
 }
 stop=true;return -1;
}
void notice(string msg){if(!stop&&!cancel){int n=0;pick("LionDen",{"Volver"},n,"A / B  Volver",msg);}}
string keyinput(){
 SwkbdState kb;char s[96]={};
 swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,70);swkbdSetHintText(&kb,tr("Buscar manga").c_str());
 swkbdSetValidation(&kb,SWKBD_NOTEMPTY_NOTBLANK,0,0);
 return swkbdInputText(&kb,s,sizeof s)==SWKBD_BUTTON_CONFIRM?s:"";
}
string path(string name){return paths::GetSdmcBase()+"/"+name;}
List load(string name){
 List v;FILE*f=fopen(path(name).c_str(),"r");if(!f)f=fopen(path(name+".old").c_str(),"r");if(!f)return v;
 // The chapter parser supports up to 4000 chapters; retain the complete index.
 const size_t limit=starts(name,"index15")?4001:1000;
 char line[1024];while(v.size()<limit&&fgets(line,sizeof line,f)){
  string s=line;s.resize(s.find_first_of("\r\n")==string::npos?s.size():s.find_first_of("\r\n"));
  if(!s.empty()&&s.find_first_of("\\:") == string::npos && s.find('/')==string::npos)v.push_back(s);
  else if(series(s,base(s)) || ((starts(name,"resume")||starts(name,"index15"))&&starts(s,"https://")))v.push_back(s);
 }fclose(f);return v;
}
bool save(string name,const List&v){
 string file=path(name),tmp=file+".new",old=file+".old";
 FILE*f=fopen(tmp.c_str(),"w");if(!f)return false;
 bool ok=true;for(auto&s:v)if(fprintf(f,"%s\n",s.c_str())<0)ok=false;
 if(fclose(f)||!ok)return false;
 remove(old.c_str());rename(file.c_str(),old.c_str());
 if(rename(tmp.c_str(),file.c_str())){rename(old.c_str(),file.c_str());return false;}
 remove(old.c_str());return true;
}
static bool languageReady=false;
static void chooseLanguage(bool first){
 int pos=english?1:0;
 int selected=pick("Idioma / Language",{"Espanol","English"},pos,"A  OK");
 if(selected<0){if(first)stop=false;return;}
 if(save("language",{selected==1?"en":"es"})){english=selected==1;languageReady=true;}
 else notice("Error de escritura");
}
static void initLanguage(){
 if(languageReady)return;
 auto v=load("language");
 if(!v.empty()&&(v[0]=="en"||v[0]=="es")){english=v[0]=="en";languageReady=true;return;}
 chooseLanguage(true);
}
void recent(string file){List v=load("history");v.erase(remove(v.begin(),v.end(),file),v.end());v.insert(v.begin(),file);if(v.size()>300)v.resize(300);if(!save("history",v))notice("No se pudo guardar el historial.");}
int progress(void*,curl_off_t,curl_off_t,curl_off_t,curl_off_t){
 hidScanInput();if(hidKeysDown()&KEY_B)cancel=true;
 if(!aptMainLoop())stop=true;
 return stop||cancel;
}
size_t receive(char*ptr,size_t size,size_t n,void*data){
 string&s=*(string*)data;if(!policy::WithinResponseLimit(s,size,n,policy::kMaxResponseBytes))return 0;
 size_t bytes=size*n;
 s.append(ptr,bytes);return bytes;
}
void discover(const string&,const string&);
// Share one foreground deadline across index, DNS and optional series recovery.
inline long remaining20(u64 deadline,u64 now){
 return deadline>now?(long)min<u64>(deadline-now,9000):0L;
}
struct Network{
 long lastStatus=0;
 CURLcode lastResult=CURLE_OK;
 CURL* h=nullptr;
 ~Network(){if(h)curl_easy_cleanup(h);}
 bool init(){
  if(h)return true;
  err="No se pudo iniciar la red.";
  if(!manga_online::InitNetwork())return false;
  h=curl_easy_init();if(!h)return false;
  curl_easy_setopt(h,CURLOPT_CAINFO,"romfs:/ca.pem");
  curl_easy_setopt(h,CURLOPT_PROTOCOLS_STR,"https");
  curl_easy_setopt(h,CURLOPT_REDIR_PROTOCOLS_STR,"https");
  curl_easy_setopt(h,CURLOPT_FOLLOWLOCATION,1L);
  curl_easy_setopt(h,CURLOPT_MAXREDIRS,4L);
  curl_easy_setopt(h,CURLOPT_CONNECTTIMEOUT,14L);
  curl_easy_setopt(h,CURLOPT_TIMEOUT,25L);
  curl_easy_setopt(h,CURLOPT_NOSIGNAL,1L);
  curl_easy_setopt(h,CURLOPT_IPRESOLVE,CURL_IPRESOLVE_V4);
  curl_easy_setopt(h,CURLOPT_USERAGENT,"Manga3DS/0.1.1 (manga-cli)");
  curl_easy_setopt(h,CURLOPT_ACCEPT_ENCODING,"gzip, deflate");
  curl_easy_setopt(h,CURLOPT_WRITEFUNCTION,receive);
  curl_easy_setopt(h,CURLOPT_XFERINFOFUNCTION,progress);
  curl_easy_setopt(h,CURLOPT_NOPROGRESS,0L);
  return true;
 }
 bool get(string url,string&dest,string ref="",string*finalUrl=nullptr,long timeout=25L,u64 deadline=0){
  lastStatus=0;lastResult=CURLE_FAILED_INIT;
  if(cancel||stop||!init())return false;
  long left=deadline?remaining20(deadline,osGetTime()):timeout*1000L;
  if(left<=0){err="Tiempo agotado al abrir el capitulo.";lastResult=CURLE_OPERATION_TIMEDOUT;return false;}
  curl_easy_setopt(h,CURLOPT_TIMEOUT_MS,left);
  dest.clear();curl_easy_setopt(h,CURLOPT_URL,url.c_str());
  curl_easy_setopt(h,CURLOPT_WRITEDATA,&dest);
  curl_easy_setopt(h,CURLOPT_REFERER,ref.empty()?nullptr:ref.c_str());
  auto rc=curl_easy_perform(h);
  if(!deadline && rc==CURLE_COULDNT_RESOLVE_HOST && !cancel && !stop){dest.clear();rc=curl_easy_perform(h);}
  long code=0;curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&code);
  lastStatus=code;lastResult=rc;
  if(rc){audit19::httpf("menu_http provider=%c kind=%s curl=%d status=%ld bytes=%lu\n",base(url)==K?'K':'P',series(url,base(url))?"series":"other",(int)rc,code,(unsigned long)dest.size());err=string("Red: ")+curl_easy_strerror(rc)+" ("+to_string((int)rc)+")";return false;}
  if(code!=200||dest.empty()){err="HTTP "+to_string(code)+" / respuesta vacia o bloqueada";return false;}
  char*u=nullptr;curl_easy_getinfo(h,CURLINFO_EFFECTIVE_URL,&u);
  if(finalUrl&&u)*finalUrl=u;
  return true;
 }
 // Ask for metadata only. Missing/blocked HEAD requests are not zero-byte
 // pages, and are never replaced with an expensive full image download.
 uint64_t imageSize(const string &url,const string &ref,u64 deadline){
  if(cancel||stop||!init())return 0;
  const u64 now=osGetTime();if(now>=deadline)return 0;
  const long left=(long)min<u64>(3500,deadline-now);
  if(left<=0)return 0;
  curl_easy_setopt(h,CURLOPT_URL,url.c_str());
  curl_easy_setopt(h,CURLOPT_REFERER,ref.c_str());
  curl_easy_setopt(h,CURLOPT_TIMEOUT_MS,left);
  curl_easy_setopt(h,CURLOPT_ACCEPT_ENCODING,"identity");
  string ignored;
  curl_easy_setopt(h,CURLOPT_WRITEDATA,&ignored);
  curl_easy_setopt(h,CURLOPT_NOBODY,1L);
  auto rc=curl_easy_perform(h);
  long status=0;curl_off_t bytes=-1;char *type=nullptr;
  curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&status);
  curl_easy_getinfo(h,CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,&bytes);
  curl_easy_getinfo(h,CURLINFO_CONTENT_TYPE,&type);
  const bool valid=rc==CURLE_OK&&status==200&&bytes>0&&bytes<=(curl_off_t)policy::kMaxResponseBytes&&
   (!type||starts(type,"image/")||starts(type,"application/octet-stream"));
  curl_easy_setopt(h,CURLOPT_NOBODY,0L);
  curl_easy_setopt(h,CURLOPT_HTTPGET,1L);
  curl_easy_setopt(h,CURLOPT_ACCEPT_ENCODING,"gzip, deflate");
  return valid?(uint64_t)bytes:0;
 }
 List search(string query,string b){
  display("Buscando",{},0,"B  Cancelar",b+"  /  "+query);
  if(!init())return {};
  char*e=curl_easy_escape(h,query.c_str(),0);if(!e)return {};
  string q=e;curl_free(e);
  string html,finalUrl;
  if(!get(b+(b==K?"/page/1?search="+q+"&search_by=m_name":"/search?q="+q),html,"",&finalUrl))return {};
  discover(html,b);
  if(series(finalUrl,b))return {finalUrl};
  err="Sin resultados en "+b;
  return links(html,b);
 }
};
string filename(string parent,string chapter){
 unsigned hash=2166136261u;for(unsigned char c:chapter)hash=(hash^c)*16777619u;
 char suffix[25];snprintf(suffix,sizeof suffix," %c-%08x.cbz",base(parent)==K?'K':'P',hash);
 string s=pretty(last(parent)).substr(0,42)+" - "+num(chapter).substr(0,15);
 for(char&c:s)if(!isalnum((unsigned char)c)&&c!='-'&&c!=' '&&c!='.')c='_';
 return s+suffix;
}
bool exists(string file){return access((paths::GetBookDir()+"/"+file).c_str(),F_OK)==0;}
static uint64_t localBytes(const string &file){
 FILE *f=fopen((paths::GetBookDir()+"/"+file).c_str(),"rb");if(!f)return 0;
 long size=fseek(f,0,SEEK_END)==0?ftell(f):-1;fclose(f);return size>0?(uint64_t)size:0;
}
template<class Client> bool download(Client&net,string chapter,string file,string batch="",const List *prepared=nullptr,uint64_t *written=nullptr){
 if(written)*written=0;
 if(exists(file))return true;
 display("Abriendo",{},0,"B  Cancelar",batch+file);
 List imgs;
 if(prepared)imgs=*prepared;
 else {string html;if(!net.get(chapter,html))return false;imgs=pages(move(html),base(chapter));}
 if(imgs.empty()||imgs.size()>800){err="No hay paginas compatibles. Prueba otra fuente.";return false;}
 string full=paths::GetBookDir()+"/"+file,tmp=path("download.part");
 remove(tmp.c_str());
 zipFile z=zipOpen(tmp.c_str(),APPEND_STATUS_CREATE);
 if(!z){err="Error al crear el CBZ en la SD.";return false;}
 string data;bool ok=true;size_t total=0;
 for(unsigned i=0;i<imgs.size();i++){
  display("Descargando",{},0,"B  Cancelar",batch+to_string(i+1)+"/"+to_string(imgs.size())+"  |  "+manga_download_size::Format(total)+"\n"+file,100*i/imgs.size());
  if(!net.get(imgs[i],data,chapter)&&!net.get(imgs[i],data,chapter)){ok=false;if(cancel)audit19::eventf("download_cancel",(int)i,"total=%d",(int)imgs.size());break;}
  bool jpg=starts(data,"\xff\xd8\xff"),png=starts(data,"\x89PNG\r\n\x1a\n");
  if((jpg&&(data.size()<4||data.find("\xff\xd9",2)==string::npos))||(png&&data.find("IEND")==string::npos)||(!jpg&&!png)){err="Pagina "+to_string(i+1)+" sin JPEG/PNG. Prueba otra fuente.";ok=false;break;}
  total+=data.size();if(total>512*1024*1024){err="Capitulo mayor de 512 MiB.";ok=false;break;}
  char name[24];snprintf(name,sizeof name,"%04u.%s",i+1,jpg?"jpg":"png");
  if(zipOpenNewFileInZip(z,name,nullptr,nullptr,0,nullptr,0,nullptr,0,0)!=ZIP_OK){ok=false;err="No se pudo crear la pagina.";break;}
  int result=zipWriteInFileInZip(z,data.data(),data.size());
  if(zipCloseFileInZip(z)!=ZIP_OK||result!=ZIP_OK){ok=false;err="Error de escritura. Comprueba la SD.";break;}
 }
 if(zipClose(z,nullptr)!=ZIP_OK){ok=false;err="No se pudo cerrar el archivo.";}
 if(ok&&rename(tmp.c_str(),full.c_str())){ok=false;err="Error al guardar el capitulo.";}
 if(!ok)remove(tmp.c_str());
 if(ok&&written)*written=localBytes(file);
 return ok;
}
List local(){
 List out;DIR*d=opendir(paths::GetBookDir().c_str());if(!d)return out;
 while(auto e=readdir(d)){string s=e->d_name;if(s.size()>4&&s.substr(s.size()-4)==".cbz")out.push_back(s);}
 closedir(d);sort(out.begin(),out.end());return out;
}
string nameOf(string s){return (base(s)==K?"[K] ":"[P] ")+pretty(last(s));}
#include "manga_ui.inc"
#include "manga_prediction.inc"
// Bound metadata probing to a small sample and a shared time budget. HEAD
// sizes are useful even when a provider won't expose every image length.
static uint64_t estimateChapter(Network &net,const string &chapter,size_t limit,u64 deadline,List *prepared=nullptr){
 if(cancel||stop||osGetTime()>=deadline)return 0;
 string html;if(!net.get(chapter,html,"",nullptr,5L,deadline))return 0;
 List imgs=pages(move(html),base(chapter));
 if(imgs.empty()||imgs.size()>policy::kMaxPages)return 0;
 if(prepared)*prepared=imgs;
 manga_download_size::Estimate sizes;
 for(size_t i:manga_download_size::SampleIndices(imgs.size(),limit)){
  if(cancel||stop||osGetTime()>=deadline)break;
  display("Calculando tamano",{},0,"B  Cancelar",tr("Paginas")+": "+to_string(imgs.size())+" / "+tr("Muestra")+": "+to_string(sizes.measured));
  sizes.Add(net.imageSize(imgs[i],chapter,deadline));
 }
 return manga_download_size::ChapterBytes(sizes,imgs.size());
}
static bool confirmDownload(uint64_t bytes,size_t count,size_t already,size_t sampled,size_t sample_count){
 if(stop||cancel)return false;
 uint64_t free=0;const bool haveFree=sd_space_query::Query(&free,nullptr);
 string info=tr("Nuevos")+": "+to_string(count)+" / "+tr("En la consola")+": "+to_string(already)+"\n";
 info+=tr("Tamano estimado")+": "+(bytes?manga_download_size::Format(bytes):tr("Desconocido"))+"\n";
 if(haveFree)info+=tr("SD libre")+": "+manga_download_size::Format(free)+"\n";
 if(bytes&&haveFree&&bytes>free)info+=tr("Puede faltar espacio");
 else if(sample_count)info+=tr("Muestra")+": "+to_string(sampled)+"/"+to_string(sample_count)+" "+tr("Capitulos");
 int pos=0;return pick("Descargas",{"Confirmar","Cancelar"},pos,"B  Cancelar",info)==0;
}
// Reuse the one-chapter CBZ writer, one chapter at a time. Completed files
// remain usable after cancellation, and a retry skips them.
static void downloadSeries(Network&net,const string&parent,const List&chapters){
 List pending;size_t already=0;
 for(const auto &chapter:chapters){if(exists(filename(parent,chapter)))++already;else pending.push_back(chapter);}
 if(pending.empty()){notice(tr("Serie descargada"));return;}
 const u64 deadline=osGetTime()+25000;
 manga_download_size::Estimate sizes;
 const auto sample=manga_download_size::SampleIndices(pending.size(),3);
 for(size_t i:sample){
  if(stop||cancel||osGetTime()>=deadline)break;
  display("Calculando tamano",{},0,"B  Cancelar",tr("Capitulos")+": "+to_string(i+1)+"/"+to_string(pending.size()));
  sizes.Add(estimateChapter(net,pending[i],3,deadline));
 }
 if(!confirmDownload(sizes.For(pending.size()),pending.size(),already,sizes.measured,sample.size()))return;
 List index=chapters;index.insert(index.begin(),parent);
 if(!save("index15"+idof(parent),index)){notice("Error de escritura");return;}
 size_t completed=0,added=0;uint64_t downloaded=0;
 bool failed=false;
 string failure;
 for(size_t i=0;i<chapters.size();++i){
  if(!aptMainLoop()){stop=true;break;}
  hidScanInput();if(hidKeysDown()&KEY_B){cancel=true;break;}
  const string file=filename(parent,chapters[i]);
  const bool hadFile=exists(file);
  const string batch=tr("Capitulos")+" "+to_string(i+1)+"/"+to_string(chapters.size())+"  |  "+manga_download_size::Format(downloaded)+"\n";
  uint64_t written=0;
  if(!hadFile&&!download(net,chapters[i],file,batch,nullptr,&written)){
   failed=!cancel&&!stop;failure=err;break;
  }
  if(!remember(file,parent)){failed=true;failure=tr("Error de escritura");break;}
  ++completed;
  if(!hadFile){++added;downloaded+=written;}
  if(i==0)recoverLocalCover(file);
 }
 if(stop)return;
 const bool interrupted=cancel;
 cancel=false;
 const string summary=to_string(completed)+"/"+to_string(chapters.size())+"  |  "+tr("Nuevos")+": "+to_string(added)+" ("+manga_download_size::Format(downloaded)+")";
 if(failed)notice(tr("Descarga detenida")+"  "+summary+"  /  "+tr(failure));
 else if(interrupted)notice(tr("Descarga cancelada")+"  "+summary);
 else notice(tr("Serie descargada")+"  "+summary);
}
int match12(const string &,const List &,const List &);
Progress12 resolve19(const string &parent,const List &chapters,int pos,const string &file){
 auto saved=readProgress(file);
 if(saved.page<0&&!parent.empty()&&pos>=0&&pos<(int)chapters.size()){
  auto mark=load("resume"+idof(parent));
  if(mark.size()>=2&&match12(parent,chapters,mark)==pos){
   saved=readProgress("Online - "+mark[1]);saved.file=file;
  }
 }
 return saved;
}
#include "manga_sources23.inc"
#include "manga_recovery21.inc"
Progress12 restored21;
List staged21;
void commit21(){
 const auto &p=shown12();
 if(staged21.size()!=3||p.page<0||p.file!="Online - "+staged21[1])return;
 // Persist the displayed page before replacing the old chapter reference.
 if(save("page"+idof(p.file),{p.file,to_string(p.page),to_string(p.count)})&&
    save("resume"+idof(staged21[0]),staged21))recent(staged21[0]);
 else notice("No se pudo guardar el marcador.");
 staged21.clear();
}
struct Session{
 string lastChapter;
 List lastPages;
 u64 fetchedAt=0;
 string parent;
 List chapters;
 bool direct=false,single=false,returnHome=false;
 int pos=0;
 string run(Network&net){

  while(!stop&&!chapters.empty()){
   cancel=false;
   if((single||returnHome)&&!direct)break;
   bool fast=direct;direct=false;
   int n=fast?pos:chapterView(parent,chapters,pos,net);
   if(n==-1)break;
   if(n==-2){
    List v=load("saved");auto j=find(v.begin(),v.end(),parent);
    bool add=j==v.end();if(add)v.insert(v.begin(),parent);else v.erase(j);
    notice(save("saved",v)?(add?"Serie guardada":"Serie retirada"):"Error al guardar");continue;
   }
   string file=filename(parent,chapters[pos]);
   if(n==-3){
    prediction17.reset();
    int action=0;
    const int choice=pick("Descargas",{"Descargar capitulo","Descargar serie completa"},action,"B  Cancelar",titleOf(parent));
    if(choice<0)continue;
    if(choice==1){downloadSeries(net,parent,chapters);continue;}
    if(exists(file)){notice(tr("En la consola")+": "+manga_download_size::Format(localBytes(file)));continue;}
    List prepared;
    display("Calculando tamano",{},0,"B  Cancelar",file);
    const uint64_t bytes=estimateChapter(net,chapters[pos],6,osGetTime()+25000,&prepared);
    if(!confirmDownload(bytes,1,0,0,0))continue;
    if(!single){List index=chapters;index.insert(index.begin(),parent);if(!save("index15"+idof(parent),index)){notice("Error de escritura");continue;}}
    if(download(net,chapters[pos],file,"",prepared.empty()?nullptr:&prepared)){remember(file,parent);recoverLocalCover(file);return file;}
    notice(err);continue;
   }
   if(exists(file)){prediction17.reset();remember(file,parent);return file;}
   display("Abriendo",{},0,"B  Cancelar",file);
   u64 begin=osGetTime(),deadline=begin+9000;
   string html;List urls;
   auto &pred=prediction17;
   string chapter=chapters[pos];
   string onlineName="Online - "+file;
   restored21=Progress12();
   const string chapterNo=number21(chapter);
   const bool canRepair=single&&!chapterNo.empty()&&series(parent,base(parent));
   if(canRepair)deadline=begin+12000;
   const u64 directEnd=canRepair?begin+budget23(base(parent),begin):deadline;
   audit19::eventf("chapter_route",-1,"provider=%c chapter=%s direct=%d id=%08x",
      base(parent)==K?'K':'P',chapterNo.c_str(),fast?1:0,audit19::urlId(chapter));
   Progress12 saved=resolve19(parent,chapters,pos,onlineName);
   audit19::eventf("requested_page",saved.page,"saved_page=%d saved_count=%d",saved.page,saved.count);
   // An immediate A press may come before the menu debounce.
   if(!pred.valid(chapter)&&pred.chapter!=chapter){
    pred.park();
    pred.recover(chapter,saved.page,saved.count);
   }
   if(pred.chapter!=chapter){
    if(!pred.chapter.empty())audit19::prediction("discard",pred.page,audit19::urlId(pred.chapter),"chapter_changed");
    pred.reset();
   }else if(pred.job.prepared.empty()&&pred.job.handle&&pred.job.active==chapter){
    pred.page=saved.page;pred.total=saved.count;
   }
   bool lastReuse=chapter==lastChapter&&!lastPages.empty()&&osGetTime()-fetchedAt<90000;
   bool indexReused=false,indexFromPrediction=false;
   bool ok=false;
   if(lastReuse&&!(pred.valid(chapter)&&pred.job.stamp>fetchedAt)){
    urls=lastPages;ok=true;indexReused=true;
    audit19::eventf("index_ram",saved.page,"source=session pages=%d",(int)urls.size());
    metric("chapter_ram",chapter,begin);
   }else{
    bool predValid=(pred.chapter==chapter&&pred.valid(chapter));
    if(!predValid&&pred.chapter==chapter&&pred.job.handle&&pred.job.prepared.empty()&&pred.job.active==chapter){
     audit19::prediction("index_wait",pred.page,audit19::urlId(chapter),"inflight");
     while(pred.chapter==chapter&&pred.job.handle&&!pred.valid(chapter)&&!stop){
     if(!aptMainLoop()){stop=true;break;}
      hidScanInput();if(hidKeysDown()&KEY_B){cancel=true;break;}
      pred.pump(true);
      if(pred.valid(chapter))break;
      if(osGetTime()>=directEnd||(pred.job.body.empty()&&osGetTime()-begin>3500)){
       audit19::prediction("index_timeout",pred.page,audit19::urlId(chapter),"timeout");
       pred.job.cancelRequest();break;
      }
      gspWaitForVBlank();
     }
     if(cancel||stop){
      pred.reset();
      audit19::cancel(stop?"stop":"user_cancel");
      break;
     }
     predValid=pred.valid(chapter);
    }
    if(predValid){
     urls=pred.job.urls;ok=true;indexReused=true;indexFromPrediction=true;
     audit19::eventf("index_ram",saved.page,"source=prediction pages=%d",(int)urls.size());
     metric("chapter_ram",chapter,begin);
    }else{
     if(pred.chapter==chapter&&pred.job.handle&&pred.job.prepared.empty())pred.job.cancelRequest();
     ok=net.get(chapter,html,"",nullptr,9L,canRepair?directEnd:deadline);
     if(ok&&!cancel&&!stop)urls=pages(move(html),base(chapter));
     audit19::eventf(cancel?"index_cancel":"index_http",saved.page,"ok=%d pages=%d",ok?1:0,(int)urls.size());
     metric(cancel?"chapter_cancel":"chapter_http",chapter,begin);
    }
   }
   if(cancel||stop){
    if(cancel)audit19::cancel("user_cancel");else audit19::cancel("stop");
    pred.reset();break;
   }
   if(urls.empty()||urls.size()>policy::kMaxPages){
    if(cancel||stop)break;
    bool repair=canRepair&&remaining20(deadline,osGetTime())>350;
    Repair21 fix;
    List known;
    if(repair){
     known=load("history");known.insert(known.end(),results.begin(),results.end());
     auto bookmarks=load("saved");known.insert(known.end(),bookmarks.begin(),bookmarks.end());
    }
    if(repair&&!ok&&(net.lastResult!=CURLE_OK||net.lastStatus>=500||net.lastStatus==429)){
     health23(base(parent),false,osGetTime());
     switching23(base(parent));
    }
    if(repair&&repair21(net,parent,chapter,saved,deadline,known,fix,
       !ok&&(net.lastResult!=CURLE_OK||net.lastStatus>=500||net.lastStatus==429),true)){
     if(parent!=fix.parent&&saved.page>=0&&!usableBookmark19(saved.page,saved.count,(int)fix.urls.size())){
      int choice=0;
      if(saved.page>0&&pick("Paginacion distinta",{"Abrir desde la primera pagina"},choice,
          "A  Abrir    B  Cancelar","Otra fuente / Capitulo "+chapterNo)<0){
       pred.reset();audit19::cancel("alternate_declined");break;
      }
      saved.page=0;saved.count=(int)fix.urls.size();
     }
     pred.reset();parent=fix.parent;chapters=move(fix.chapters);pos=fix.pos;
     chapter=fix.chapter;urls=move(fix.urls);single=false;returnHome=true;
     indexReused=indexFromPrediction=lastReuse=false;
     file=filename(parent,chapter);onlineName="Online - "+file;
     restored21=saved;restored21.file=onlineName;
     staged21={parent,file,chapter};
    }else{
    audit19::eventf("index_failed",saved.page,"status=%ld curl=%d repair=%d",net.lastStatus,(int)net.lastResult,repair?1:0);
    audit19::cancel(cancel?"user_cancel":"index_failed");
    if(!cancel&&!stop)notice(repair?"No se pudo reanudar. Usa Y para ver capitulos.":ok?"No hay paginas compatibles.":err);
    if(cancel||stop)break;
    continue;
    }
   }
   if(!indexReused)health23(base(parent),true,osGetTime());
   if(!indexReused||!lastReuse||indexFromPrediction){
    lastChapter=chapter;lastPages=urls;
    fetchedAt=indexFromPrediction?(pred.job.stamp?pred.job.stamp:osGetTime()):osGetTime();
   }
   const int pageCount=(int)urls.size();
   if(canRepair&&saved.page>=0&&saved.count!=pageCount){
    audit19::cancel("resume_count_changed");pred.reset();
    notice("Paginacion distinta. Usa Y para ver capitulos.");break;
   }
   int requestedPage=0;
   if(usableBookmark19(saved.page,saved.count,pageCount))requestedPage=saved.page;
   else if(saved.page>=0)audit19::eventf("saved_page_clamped",saved.page,"saved_count=%d pages=%d",saved.count,pageCount);
   audit19::eventf("saved_page",requestedPage,"saved=%d count=%d pages=%d",saved.page,saved.count,pageCount);
   file=onlineName;
   manga_online::Prepare(file,chapter,urls);
   const bool predReady=(pred.chapter==chapter&&pred.valid(chapter));
   const string requestedUrl=urls[(size_t)requestedPage];
   bool adopted=false;
   if(predReady&&!manga_online::WarmPage(chapter,requestedUrl)&&pred.job.handle&&!pred.job.active.empty()&&pred.job.active==pred.job.imageUrl&&pred.job.imageUrl==requestedUrl){
    manga_online::AdoptedTransferSource src;
    src.transferId=pred.job.transferId;src.url=pred.job.imageUrl;src.referer=chapter;src.started=pred.job.started;
    src.multi=pred.job.multi;src.handle=pred.job.handle;src.body.swap(pred.job.body);
    if(manga_online::AdoptTransfer(src)){
     pred.job.multi=nullptr;pred.job.handle=nullptr;pred.job.active.clear();
     pred.job.imageUrl.clear();pred.job.body.clear();
     adopted=true;
     audit19::prediction("image_adopted",requestedPage,audit19::urlId(src.url),"inflight",-1,-1,0,src.transferId);
    }else{
     pred.job.body.swap(src.body);
     audit19::prediction("adopt_failed",requestedPage,audit19::urlId(pred.job.imageUrl),"fallback_wait");
     u64 waitStart=osGetTime();
     while(pred.job.handle&&!pred.job.images16.count(requestedUrl)&&!stop){
     if(!aptMainLoop()){stop=true;break;}
      hidScanInput();if(hidKeysDown()&KEY_B){cancel=true;break;}
      pred.pump(true);
      if(pred.job.images16.count(requestedUrl))break;
      if(osGetTime()-waitStart>15000){
       audit19::prediction("image_wait_timeout",requestedPage,audit19::urlId(requestedUrl),"timeout");
       break;
      }
      gspWaitForVBlank();
     }
     if(cancel||stop){
      pred.reset();
      audit19::cancel(stop?"stop":"user_cancel");
      break;
     }
    }
   }
   int primes=0,skips=0;
   if(predReady){
    for(auto &pair:pred.job.images16){
     if(pair.first!=requestedUrl){++skips;continue;}
     if(manga_online::Prime15(chapter,pair.first,pair.second)){
      ++primes;metric("resume_hit",pair.first,begin);
      audit19::eventf("prediction_cached",requestedPage,"url_id=%08x bytes=%lu",audit19::urlId(pair.first),(unsigned long)pair.second.size());
     }else{++skips;metric("resume_skip",pair.first,begin);}
    }
   }
   if(predReady){
    string extra="primes="+to_string(primes)+" skips="+to_string(skips)+" adopted="+to_string(adopted?1:0);
    audit19::prediction(adopted?"image_adopted_ready":(primes>0?"image_cached":"no_prediction_image"),
      pred.page,audit19::urlId(pred.job.imageUrl),"done",200,0,0,0,extra.c_str());
   }else{
    audit19::prediction("no_prediction",saved.page,audit19::urlId(chapter),
      lastReuse?"no_index_prediction":indexFromPrediction?"index_only":"network_index");
   }
   pred.reset();
   return string(manga_online::Folder())+"/"+file;
  }
  audit19::cancel("session_end");
  prediction17.reset();
  returnHome=single=direct=false;chapters.clear();return "";
 }
};
Session session;
void warmGrid19(Prediction17 &p,const string &parent,const string &chapter){
 const auto &s=session;
 const bool exact=s.parent==parent&&s.pos>=0&&s.pos<(int)s.chapters.size()&&s.chapters[s.pos]==chapter;
 const string file="Online - "+filename(parent,chapter);
 auto mark=exact?resolve19(parent,s.chapters,s.pos,file):readProgress(file);
 p.page=mark.page;p.total=mark.count;
 if(p.recover(chapter,mark.page,mark.count))return;
 if(s.lastChapter==chapter&&!s.lastPages.empty()&&osGetTime()-s.fetchedAt<90000)
  p.seed(chapter,s.lastPages,s.fetchedAt);
 else p.job.start(chapter);
 audit19::prediction("grid_start",p.page,audit19::urlId(chapter),
   mark.page>=0?"saved_page":"no_saved_page",-1,-1,0,p.job.transferId);
}
#include "manga_home.inc"
#include "manga_passage.inc"
#include "books_menu.inc"
}
void MangaStop15(){manga_online::DropPending();m3::prediction17.reset();m3::prediction17.forget();m3::adjacent15.clear();audit19::flushAll();}
int MangaTick15(){m3::commit21();return m3::tick15();}
void MangaBoot(){m3::boot();}

#include "lionden_update_menu.inc"
#include "lionden_menu.inc"
std::string MangaMenu(){
 manga_online::DropPending();
 using namespace m3;
 commit21();staged21.clear();
 auto &p=shown12();
 if(!p.file.empty() && p.page<0)session.lastPages.clear();
 if(p.page>=0 && !save("page"+idof(p.file),{p.file,to_string(p.page),to_string(p.count)}))
  notice("No se pudo guardar la pagina.");
 p=Progress12();progressLabels.clear();
 adjacent15.clear();
 string target;target.swap(autoTarget15);
 if(target.empty()){passage15()=Passage15();target=menu();}
 prediction17.reset();prediction17.forget();
 p.file=manga_online::IsVirtual(target)?target.substr(14):target;
 bind15(target);
 requested12()=manga_online::IsVirtual(target)&&restored21.file==p.file&&!p.file.empty()?restored21:manga_online::IsVirtual(target)
  ?resolve19(session.parent,session.chapters,session.pos,p.file):readProgress(p.file);
 restored21=Progress12();
 audit19::eventf("page_restore",requested12().page,"saved=%d count=%d file_id=%08x virtual=%d",
   requested12().page,requested12().count,audit19::urlId(p.file),manga_online::IsVirtual(target)?1:0);
 return target;
}

void MangaOpenResult(int result, const std::string &target){
 m3::passage15().entry=0;
 audit19::eventf("open_result",0,"result=%d",result);
 if(result!=0){m3::staged21.clear();manga_online::DropPending();audit19::cancel("open_failed");m3::passage15()=m3::Passage15();}
 if(result==0){if(!manga_online::IsVirtual(target))m3::recent(target);else if(!m3::session.parent.empty()){
   auto &s=m3::session;
   if(!m3::staged21.empty()){m3::commit21();return;}
   m3::recent(s.parent);
   if(s.pos>=0 && s.pos<(int)s.chapters.size())
     if(!m3::save("resume"+m3::idof(s.parent),{s.parent,m3::filename(s.parent,s.chapters[s.pos]),s.chapters[s.pos]}))
       m3::notice("No se pudo guardar el capitulo.");
 }}
 else m3::notice("No se pudo abrir el CBZ. Codigo "+std::to_string(result));
}

std::string BooksMenu(){return m3::booksMenu();}
void BooksOpenResult(int result, const std::string &target){
 if(result!=0){
  m3::novelReturnToChapters=false;
  m3::notice("Could not open novel/book: "+target+" / Error "+std::to_string(result));
 }
}
