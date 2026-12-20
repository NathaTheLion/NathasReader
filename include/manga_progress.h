#pragma once
#include <string>
namespace m3 {
// Menu and renderer run on the main thread. Never publish requested pages.
struct Passage15 {
 int edge=0,entry=0,zoom=-1,restoreZoom=-1;
 bool enabled=false,fast16=false;
 void request(int direction,int page,int total,int visible){
  if(enabled && page==visible && total>0 &&
      ((direction==1&&page==total-1)||(direction==-1&&page==0)))edge=direction;
 }
};
inline Passage15 &passage15(){static Passage15 v;return v;}
inline bool usableBookmark19(int page,int savedCount,int actual){
 return actual>0 && savedCount==actual && page>=0 && page<actual;
}
struct Progress12 {
 std::string file;
 int page=-1,count=0;
 void shown(const char* name,int index,int total){
  if(name && file==name && index>=0 && index<total){page=index;count=total;}
 }
 template<class T> void restore(T* book){
  if(book && book->GetFileName() && file==book->GetFileName() && passage15().entry && book->GetPageCount()>0){
   book->SetPosition(passage15().entry>0?0:book->GetPageCount()-1);
   return;
  }
  if(book && book->GetFileName() && file==book->GetFileName() &&
     usableBookmark19(page,count,book->GetPageCount()))book->SetPosition(page);
 }
};
inline Progress12& shown12(){static Progress12 p;return p;}
inline Progress12& requested12(){static Progress12 p;return p;}
}
