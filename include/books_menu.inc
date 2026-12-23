// Books uses the existing 3DSLibris reader; catalog files are downloaded
// individually and never share Manga's chapter history or prefetch machinery.
static string bookQuery(){
 SwkbdState kb;char s[96]={};
 swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,70);
 swkbdSetHintText(&kb,"Search title or author");
 swkbdSetValidation(&kb,SWKBD_NOTEMPTY_NOTBLANK,0,0);
 return swkbdInputText(&kb,s,sizeof s)==SWKBD_BUTTON_CONFIRM?s:"";
}
static bool validEpub(const string &file){
 unzFile zip=unzOpen(file.c_str());if(!zip)return false;
 bool ok=false;
 if(unzLocateFile(zip,"META-INF/container.xml",1)==UNZ_OK&&
    unzLocateFile(zip,"mimetype",1)==UNZ_OK&&unzOpenCurrentFile(zip)==UNZ_OK){
  char mime[32]={};int n=unzReadCurrentFile(zip,mime,sizeof mime);
  ok=n==20&&memcmp(mime,"application/epub+zip",20)==0;
  if(unzCloseCurrentFile(zip)!=UNZ_OK)ok=false;
 }
 unzClose(zip);return ok;
}
struct BookTransfer{
 FILE *file;
 size_t bytes;
};
static size_t receiveBook(char *ptr,size_t size,size_t n,void *data){
 BookTransfer &t=*static_cast<BookTransfer*>(data);
 if(size&&n>(lionden_books::kMaxDownload-t.bytes)/size)return 0;
 size_t bytes=size*n,wrote=fwrite(ptr,1,bytes,t.file);t.bytes+=wrote;
 return wrote;
}
static bool downloadBook(Network &net,const lionden_books::Entry &book,const string &url,const string &filename){
 string full=paths::GetBookDir()+"/"+filename,tmp=full+".part";
 if(exists(filename)){
  if(validEpub(full))return true;
  notice("Existing EPUB is invalid. Remove or replace it on the SD card.");return false;
 }
 if(cancel||stop||!net.init())return false;
 FILE *f=fopen(tmp.c_str(),"wb");
 if(!f){notice("Cannot write to SD card.");return false;}
 CURL *h=curl_easy_init();
 if(!h){fclose(f);remove(tmp.c_str());notice("Cannot start download.");return false;}
 BookTransfer t={f,0};
 display("Downloading EPUB",{},0,"B  Cancel",book.title);
 curl_easy_setopt(h,CURLOPT_URL,url.c_str());
 curl_easy_setopt(h,CURLOPT_CAINFO,"romfs:/ca.pem");
 curl_easy_setopt(h,CURLOPT_PROTOCOLS_STR,"https");
 curl_easy_setopt(h,CURLOPT_REDIR_PROTOCOLS_STR,"https");
 curl_easy_setopt(h,CURLOPT_FOLLOWLOCATION,1L);
 curl_easy_setopt(h,CURLOPT_MAXREDIRS,4L);
 curl_easy_setopt(h,CURLOPT_IPRESOLVE,CURL_IPRESOLVE_V4);
 curl_easy_setopt(h,CURLOPT_CONNECTTIMEOUT,14L);
 curl_easy_setopt(h,CURLOPT_TIMEOUT,120L);
 curl_easy_setopt(h,CURLOPT_NOSIGNAL,1L);
 curl_easy_setopt(h,CURLOPT_USERAGENT,"LionDen (Gutenberg OPDS reader)");
 curl_easy_setopt(h,CURLOPT_WRITEFUNCTION,receiveBook);
 curl_easy_setopt(h,CURLOPT_WRITEDATA,&t);
 curl_easy_setopt(h,CURLOPT_MAXFILESIZE_LARGE,(curl_off_t)lionden_books::kMaxDownload);
 curl_easy_setopt(h,CURLOPT_XFERINFOFUNCTION,progress);
 curl_easy_setopt(h,CURLOPT_NOPROGRESS,0L);
 CURLcode rc=curl_easy_perform(h);
 long status=0;char *effective=nullptr;
 curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&status);
 curl_easy_getinfo(h,CURLINFO_EFFECTIVE_URL,&effective);
 bool trusted=effective&&!lionden_books::TrustedUrl(effective).empty();
 curl_easy_cleanup(h);
 bool closed=fclose(f)==0;
 bool ok=!cancel&&!stop&&rc==CURLE_OK&&status==200&&trusted&&closed&&t.bytes>0&&validEpub(tmp);
 if(ok)ok=rename(tmp.c_str(),full.c_str())==0;
 if(!ok){remove(tmp.c_str());if(!cancel&&!stop)notice("EPUB download failed. Check connection, free space and retry.");}
 return ok;
}
static string bookLocalLabel(const string &file){
 string id=lionden_books::LocalId(file);
 if(!id.empty()){
  auto v=load("bookpg"+id);if(!v.empty())return v[0]+(v.size()>1?" - "+v[1]:"");
 }
 return file;
}
static List bookFiles(){
 List out;
 DIR *dir=opendir(paths::GetBookDir().c_str());if(!dir)return out;
 while(auto e=readdir(dir)){
  string name=e->d_name;
  if(name.empty()||name[0]=='.'||name.find_first_of("/\\")!=string::npos)continue;
  if(!app_flow_utils::ShouldIndexBookFilename(name.c_str())||app_flow_utils::DetectBookFormat(name.c_str())==FORMAT_CBZ)continue;
  struct stat st;
  if(stat((paths::GetBookDir()+"/"+name).c_str(),&st)==0&&S_ISREG(st.st_mode))out.push_back(name);
 }
 closedir(dir);
 sort(out.begin(),out.end());
 return out;
}
static bool fetchBooks(Network &net,const string &url,lionden_books::Feed &feed){
 string xml,effective;
 display("Searching books",{},0,"B  Cancel","Project Gutenberg");
 return net.get(url,xml,"",&effective)&&!lionden_books::TrustedUrl(effective).empty()&&lionden_books::Parse(xml,feed);
}
static string browseBooks(Network &net){
 using namespace lionden_books;
 string q=bookQuery();if(q.empty())return "";
 vector<string> pageUrls={SearchUrl(q)};
 int page=0;
 Feed feed;
 while(!stop){
  cancel=false;
  if(!fetchBooks(net,pageUrls[page],feed)){if(!cancel)notice("Book catalog unavailable. Try again later.");return "";}
  if(feed.entries.empty()){notice("No books found.");return "";}
  List labels;for(const Entry &b:feed.entries)labels.push_back(b.title+(b.author.empty()?"":" - "+b.author));
  const size_t count=labels.size();
  if(!feed.next.empty())labels.push_back("Next page >");
  if(page>0)labels.push_back("< Previous page");
  int pos=0;
  while(!stop){
   int selected=pick("Online books",labels,pos,"Project Gutenberg / A  Select");
   if(selected<0)return "";
   if((size_t)selected>=count){
    if((size_t)selected==count&&!feed.next.empty()){
     if(page>=99||feed.next==pageUrls[page]){notice("End of available results.");continue;}
     if(page+1==(int)pageUrls.size())pageUrls.push_back(feed.next);
     ++page;
    }else if(page>0)--page;
    break;
   }
   Entry b=feed.entries[selected];
   string file=LocalFile(b.id),url=b.epub;
   bool present=exists(file);
   int action=0;
   string info=b.title+"\n"+b.author;
   if(pick("Book details",{present?"Read offline":"Download and read","Back"},action,"A Select / B Back",info)!=0)continue;
   if(!present&&url.empty()){
    Feed detail;
    if(fetchBooks(net,DetailUrl(b.id),detail)){
     for(const Entry &entry:detail.entries)if(entry.id==b.id){url=entry.epub;break;}
    }
    if(cancel){cancel=false;continue;}
   }
   if(!present&&url.empty()){notice("No EPUB offered for this title.");continue;}
   if(downloadBook(net,b,url,file)){
    List meta={SafeLabel(b.title),SafeLabel(b.author)};
    // Metadata is optional; the ID-based EPUB remains readable even if this write fails.
    save("bookpg"+b.id,meta);
    return file;
   }
   cancel=false;
  }
 }
 return "";
}
static string booksMenu(){
 using namespace lionden_books;
 stop=false;cancel=false;hidSetRepeatParameters(20,5);
 auto language=load("language");english=language.empty()||language[0]=="en";
 Network net;int pos=0;
 while(!stop&&aptMainLoop()){
  cancel=false;
  int action=pick("Books",{"Search online books","Downloaded / imported books","Return to Lion's Den"},pos,"A Select / B Back");
  if(action<0||action==2){if(!aptShouldClose())lionden_back();return "";}
  if(action==0){
   string file=browseBooks(net);if(!file.empty())return file;
  }else{
   List files=bookFiles(),labels;
   for(const auto &file:files)labels.push_back(bookLocalLabel(file));
   if(files.empty()){notice("No books yet. Search online or copy EPUB/PDF/TXT files into the manga3ds/book folder.");continue;}
   int localPos=0;
   int selected=pick("Offline books",labels,localPos,"A Read / B Back");
   if(selected>=0)return files[selected];
  }
 }
 if(!aptShouldClose())lionden_back();
 return "";
}
