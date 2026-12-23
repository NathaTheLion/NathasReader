#include <cassert>
#include <fstream>
#include <iterator>
#include <map>
#include <sys/stat.h>
#include "lionden_novels.h"
#include "lionden_book_catalog.h"
#ifndef S_ISREG
#define S_ISREG(m) (((m)&_S_IFMT)==_S_IFREG)
#endif
namespace paths {
inline std::string GetBookDir(){return ".";}
}
struct SwkbdState {};
enum {SWKBD_TYPE_NORMAL,SWKBD_NOTEMPTY_NOTBLANK,SWKBD_BUTTON_CONFIRM};
void swkbdInit(SwkbdState*,int,int,int){}
void swkbdSetHintText(SwkbdState*,const char*){}
void swkbdSetValidation(SwkbdState*,int,int,int){}
int swkbdInputText(SwkbdState*,char*,size_t){return -1;}
bool aptMainLoop(){return true;}
namespace m3 {
bool stop=false,cancel=false;
std::map<string,List> prefs;
std::vector<int> selections;
List testNotices;
List load(const string &key){return prefs[key];}
bool save(const string &key,const List &value){prefs[key]=value;return true;}
void display(string,const List&,int,string,string){}
void notice(string text){testNotices.push_back(text);}
int pick(string,const List &labels,int &pos,string,string=""){
 assert(!selections.empty());
 int n=selections.front();selections.erase(selections.begin());
 assert(n<0||n<(int)labels.size());
 if(n>=0)pos=n;
 return n;
}
struct Network{
 std::map<string,string> pages;int requests=0;
 bool get(string url,string &html,string,string *effective){
  ++requests;
  if(!pages.count(url))return false;
  html=pages[url];*effective=url;return true;
 }
};
#include "novelfull_menu.inc"
}
int main(){
 using namespace m3;
 using namespace lionden_novels;
 Network net;
 const string seriesId="lionden-host-test-only";
 const string ch="chapter-1";
 const string file=CacheFile(seriesId,ch);
 // Refuse to overwrite any existing file with the test-only name.
 assert(!localNovelChapter(file));
 {
  std::ifstream existing(file,std::ios::binary);
  assert(!existing.good());
 }
 net.pages[kHost+"/most-popular?page=1"]="<h3 class='novel-title'><a href='/"+seriesId+".html'>Original Test Novel</a></h3>";
 net.pages[SeriesUrl(seriesId)]="<ul class='list-chapter'><li><a href='/"+seriesId+"/"+ch+".html'>Chapter 1</a></li></ul>";
 net.pages[ChapterUrl(seriesId,ch)]="<div id='chapter-content'><p>Synthetic test passage.</p></div>";
 selections={0,0};
 assert(browseNovels(net,true)==file);
 assert(selections.empty()&&m3::testNotices.empty());
 assert(net.requests==3&&novelLast.valid()&&novelReturnToChapters);
 assert(novelLast.series==seriesId&&novelLast.chapter==ch&&novelLast.page==1);
 std::ifstream in(file,std::ios::binary);
 string text((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
 in.close();assert(text=="Original Test Novel\nChapter 1\n\nSynthetic test passage.\n");
 Network offline;
 assert(openNovelChapter(offline,novelLast)==file&&offline.requests==0);
 NovelResume old=novelLast;
 novelLast=NovelResume();loadNovelResume();
 assert(novelLast.valid()&&novelLast.series==old.series&&novelLast.chapter==old.chapter);
 assert(std::remove(file.c_str())==0);
}
