// NovelFull is a distinct source. Only fetch pages chosen by the user;
// reuse the native local TXT reader instead of introducing a web view.
struct NovelResume {
 string series,title,chapter,chapterTitle;
 int page=1;
 bool valid()const{return lionden_novels::Slug(series)&&lionden_novels::Slug(chapter)&&page>=1&&page<=10000;}
};
static NovelResume novelLast;
static bool novelReturnToChapters=false;
static string novelQuery(){
 SwkbdState kb;char s[96]={};
 swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,70);
 swkbdSetHintText(&kb,"Search novels by title");
 swkbdSetValidation(&kb,SWKBD_NOTEMPTY_NOTBLANK,0,0);
 return swkbdInputText(&kb,s,sizeof s)==SWKBD_BUTTON_CONFIRM?s:"";
}
static void loadNovelResume(){
 if(novelLast.valid())return;
 List v=load("novelfull-last");
 if(v.size()!=5)return;
 NovelResume r;r.series=v[0];r.chapter=v[1];r.title=v[2];r.chapterTitle=v[3];
 if(v[4].empty()||v[4].size()>5||v[4].find_first_not_of("0123456789")!=string::npos)return;
 r.page=atoi(v[4].c_str());
 if(r.valid())novelLast=r;
}
static void saveNovelResume(const NovelResume &r){
 novelLast=r;
 string title=lionden_books::SafeLabel(r.title),chapter=lionden_books::SafeLabel(r.chapterTitle);
 save("novelfull-last",{r.series,r.chapter,title.empty()?r.series:title,chapter.empty()?r.chapter:chapter,to_string(r.page)});
}
static bool fetchNovel(Network &net,const string &url,string &html,const string &detail){
 string finalUrl;
 if(lionden_novels::Trusted(url).empty())return false;
 display("NovelFull",{},0,"B  Cancel",detail);
 if(!net.get(url,html,"",&finalUrl)||lionden_novels::Trusted(finalUrl).empty()||html.size()>lionden_novels::kMaxHtml){
   if(!cancel&&!stop)notice("NovelFull unavailable (HTTP "+to_string(net.lastStatus)+", network "+to_string((int)net.lastResult)+"). Try again later.");
  return false;
 }
 return true;
}
static bool localNovelChapter(const string &file){
 if(file.empty())return false;
 struct stat st;
 return stat((paths::GetBookDir()+"/"+file).c_str(),&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0;
}
static string openNovelChapter(Network &net,const NovelResume &r){
 using namespace lionden_novels;
 if(!r.valid())return "";
 string file=CacheFile(r.series,r.chapter);
 if(!localNovelChapter(file)){
  string html,body;
  if(!fetchNovel(net,ChapterUrl(r.series,r.chapter),html,"Loading "+r.chapterTitle))return "";
  if(!ChapterText(html,body)){notice("Could not read the chapter text. It may be unavailable.");return "";}
  string full=paths::GetBookDir()+"/"+file,tmp=full+".part";
  FILE *f=fopen(tmp.c_str(),"wb");
  if(!f){notice("Cannot write to SD card.");return "";}
  // UTF-8 text with a human-readable chapter heading, native reader layout.
  string text=r.title+"\n"+r.chapterTitle+"\n\n"+body+"\n";
  bool ok=fwrite(text.data(),1,text.size(),f)==text.size();
  if(fclose(f)!=0)ok=false;
  if(ok&&!localNovelChapter(file))ok=rename(tmp.c_str(),full.c_str())==0;
  else if(ok){remove(tmp.c_str());}
  if(!ok){remove(tmp.c_str());notice("Could not save chapter. Check SD space.");return "";}
 }
 saveNovelResume(r);
 novelReturnToChapters=true;
 return file;
}
static int novelPageJump(int current,int last){
 SwkbdState kb;char s[8]={};
 swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,5);
 swkbdSetHintText(&kb,"Chapter list page");
 swkbdSetValidation(&kb,SWKBD_NOTEMPTY_NOTBLANK,0,0);
 if(swkbdInputText(&kb,s,sizeof s)!=SWKBD_BUTTON_CONFIRM)return current;
 string value=s;
 if(value.empty()||value.find_first_not_of("0123456789")!=string::npos)return current;
 int p=atoi(value.c_str());
 return p>=1&&p<=last?p:current;
}
struct NovelChapterPage{
 string series;
 int page=0,last=0;
 lionden_novels::Entries entries;
};
static NovelChapterPage novelChapterPage;
static string novelChapters(Network &net,const string &series,const string &title,int page=1,const string &selectedChapter=""){
 using namespace lionden_novels;
 if(!Slug(series))return "";
 string focus=selectedChapter;
 while(!stop&&aptMainLoop()){
  cancel=false;
  auto &cache=novelChapterPage;
  if(cache.series!=series||cache.page!=page||cache.entries.empty()){
   string html;
   if(!fetchNovel(net,SeriesUrl(series,page),html,title+" / Page "+to_string(page)))return "";
   auto found=Chapters(html,series);
   if(found.empty()){notice("No chapters found on this page.");return "";}
   cache.series=series;cache.page=page;cache.entries=move(found);
   cache.last=LastPage(html,"/"+series+".html",page);
  }
  List labels;int pos=0;
  for(size_t i=0;i<cache.entries.size();++i){
   const auto &c=cache.entries[i];
   labels.push_back((localNovelChapter(CacheFile(series,c.id))?"[SD] ":"")+c.title);
   if(c.id==focus)pos=(int)i;
  }
  // Display page controls first so they are always accessible via L.
  List controls;
  if(page>1)controls.push_back("< Previous page");
  if(page<cache.last)controls.push_back("Next page >");
  if(cache.last>1)controls.push_back("Jump to page...");
  const int count=(int)labels.size();
  labels.insert(labels.begin(),controls.begin(),controls.end());
  pos+=(int)controls.size();
  bool changedPage=false;
  while(!stop){
   const string heading="Chapters "+to_string(page)+"/"+to_string(cache.last);
   int n=pick(heading,labels,pos,"A Read / B Back",title);
   if(n<0)return "";
   if(n<(int)controls.size()){
    int next=page;
    if(controls[n]=="< Previous page")--next;
    else if(controls[n]=="Next page >")++next;
    else next=novelPageJump(page,cache.last);
    if(next!=page){page=next;focus.clear();changedPage=true;break;}
    continue;
   }
   const int index=n-(int)controls.size();
   if(index<0||index>=count)continue;
   const auto c=cache.entries[index];
   NovelResume r;r.series=series;r.title=title;r.chapter=c.id;r.chapterTitle=c.title;r.page=page;
   string file=openNovelChapter(net,r);
   if(!file.empty())return file;
   cancel=false;
  }
  if(!changedPage)return "";
 }
 return "";
}
static string browseNovels(Network &net,bool popular){
 using namespace lionden_novels;
 string q;
 if(!popular){q=novelQuery();if(q.empty())return "";}
 const string route=popular?"/most-popular":"/search";
 const string base=kHost+route+(popular?"":"?keyword="+lionden_books::EncodeQuery(q));
 int page=1;
 while(!stop&&aptMainLoop()){
  cancel=false;
  string html;
   const string url=base+(page==1?"":(popular?"?":"&")+string("page=")+to_string(page));
   if(!fetchNovel(net,url,html,popular?"Popular novels":q))return "";
  Entries entries=Catalog(html);
   if(entries.empty()){notice("No novel titles returned (HTTP 200, "+to_string(html.size())+" bytes). Try a different title or Popular novels.");return "";}
  int maxPage=LastPage(html,route,page);
  List labels;for(const Entry &e:entries)labels.push_back(e.title);
  const int count=(int)labels.size();
  if(page>1)labels.push_back("< Previous page");
  if(page<maxPage)labels.push_back("Next page >");
  int pos=0;
  while(!stop){
   int n=pick(popular?"Popular novels":"Novel search",labels,pos,"NovelFull / A Select");
   if(n<0)return "";
   if(n>=count){
    if(labels[n]=="Next page >")++page;else --page;
    break;
   }
   string file=novelChapters(net,entries[n].id,entries[n].title);
   if(!file.empty())return file;
   cancel=false;
  }
 }
 return "";
}
