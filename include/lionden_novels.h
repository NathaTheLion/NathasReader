#pragma once
#include "manga_parse.h"
#include <cstdint>
#include <cstdio>

namespace lionden_novels {
using std::string;
using std::vector;
constexpr size_t kMaxHtml=2u*1024u*1024u;
constexpr size_t kMaxChapter=512u*1024u;
const string kHost="https://novelfull.com";

inline string Lower(string s){
 for(char &c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
 return s;
}
inline bool Slug(const string &s){
 if(s.empty()||s.size()>180)return false;
 for(char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return false;
 return true;
}
inline string Trusted(string url){
 if(m3::starts(url,"//novelfull.com/")||m3::starts(url,"//www.novelfull.com/"))url="https:"+url;
 for(const string &host:{"http://novelfull.com","https://www.novelfull.com","http://www.novelfull.com"})
  if(m3::starts(url,host+"/")){url=kHost+url.substr(host.size());break;}
 if(m3::starts(url,"/")&&!m3::starts(url,"//"))url=kHost+url;
 if(!m3::starts(url,kHost+"/")||url.size()>1024||url.find_first_of("\r\n\t \\#")!=string::npos||url.find("..")!=string::npos)return "";
 return url;
}
inline string Path(const string &url){
 string u=Trusted(url.substr(0,url.find('#')));
 if(u.empty())return "";
 return u.substr(kHost.size(),u.find('?')==string::npos?string::npos:u.find('?')-kHost.size());
}
inline string SeriesId(const string &url){
 string s=Path(url);
 if(s.size()<7||s.substr(s.size()-5)!=".html")return "";
 s=s.substr(1,s.size()-6);
 return Slug(s)?s:"";
}
inline string ChapterId(const string &url,const string &series){
 string s=Path(url),prefix="/"+series+"/";
 if(!Slug(series)||!m3::starts(s,prefix)||s.size()<=prefix.size()+5||s.substr(s.size()-5)!=".html")return "";
 s=s.substr(prefix.size(),s.size()-prefix.size()-5);
 return Slug(s)?s:"";
}
inline string SeriesUrl(const string &series,int page=1){
 if(!Slug(series)||page<1||page>10000)return "";
 return kHost+"/"+series+".html"+(page>1?"?page="+std::to_string(page):"");
}
inline string ChapterUrl(const string &series,const string &chapter){
 return Slug(series)&&Slug(chapter)?kHost+"/"+series+"/"+chapter+".html":"";
}
inline string CacheFile(const string &series,const string &chapter){
 if(!Slug(series)||!Slug(chapter))return "";
 uint64_t hash=14695981039346656037ull;
 for(unsigned char c:series+"/"+chapter)hash=(hash^c)*1099511628211ull;
 char suffix[24];std::snprintf(suffix,sizeof suffix,"%016llx.txt",(unsigned long long)hash);
 return "NF - "+m3::pretty(series).substr(0,65)+" - "+m3::pretty(chapter).substr(0,45)+" - "+suffix;
}
inline bool HasClass(const string &raw,const string &name){
 string classes=m3::attr(raw,"class");
 size_t p=0;
 while(p<classes.size()){
  while(p<classes.size()&&m3::htmlSpace(classes[p]))++p;
  size_t end=p;while(end<classes.size()&&!m3::htmlSpace(classes[end]))++end;
  if(end>p&&classes.compare(p,end-p,name)==0)return true;
  p=end;
 }
 return false;
}
struct Token {
 bool tag=false,close=false,self=false;
 size_t begin=0,end=0;
 string name,raw;
};
inline size_t FindI(const string &s,const string &needle,size_t pos){
 for(;pos+needle.size()<=s.size();++pos)if(m3::startsI(s,pos,needle))return pos;
 return string::npos;
}
inline bool HiddenTag(const string &name){
 return name=="script"||name=="style"||name=="noscript"||name=="iframe"||name=="ins"||name=="svg";
}
// A bounded, tolerant tokenizer: comments and raw script/style blocks are
// skipped, closing tags and quoted '>' are recognized without running JS.
inline bool Next(const string &html,size_t &pos,Token &t){
 while(pos<html.size()){
  t=Token();t.begin=pos;
  if(html[pos]!='<'){
   pos=html.find('<',pos);if(pos==string::npos)pos=html.size();
   t.end=pos;return true;
  }
  if(html.compare(pos,4,"<!--")==0){
   size_t end=html.find("-->",pos+4);pos=end==string::npos?html.size():end+3;continue;
  }
  size_t at=pos+1;
  if(at<html.size()&&html[at]=='/'){t.close=true;++at;}
  const size_t start=at;
  while(at<html.size()&&(std::isalnum(static_cast<unsigned char>(html[at]))||html[at]=='-'||html[at]==':'))++at;
  if(at==start){
   if(start<html.size()&&(html[start]=='!'||html[start]=='?')){
    size_t end=m3::tagEnd(html,start);pos=end==string::npos?html.size():end+1;continue;
   }
   t.end=++pos;return true;
  }
  size_t end=m3::tagEnd(html,at);
  if(end==string::npos){pos=html.size();return false;}
  t.tag=true;t.name=Lower(html.substr(start,at-start));
  t.raw=html.substr(pos,end-pos+1);
  size_t tail=end;while(tail>at&&m3::htmlSpace(html[tail-1]))--tail;
  t.self=tail>at&&html[tail-1]=='/';
  pos=end+1;t.end=pos;
  if(!t.close&&!t.self&&HiddenTag(t.name)){
   size_t stop=FindI(html,"</"+t.name,pos);
   if(stop==string::npos){pos=html.size();return false;}
   end=m3::tagEnd(html,stop);pos=end==string::npos?html.size():end+1;
   continue;
  }
  return true;
 }
 return false;
}
struct Region{size_t begin,end;};
inline bool Inner(const string &html,const Token &start,size_t &pos,Region &range){
 if(!start.tag||start.close||start.self)return false;
 int depth=1;Token t;
 range.begin=start.end;
 while(Next(html,pos,t)){
  if(!t.tag||t.name!=start.name||t.self)continue;
  if(t.close){if(--depth==0){range.end=t.begin;return true;}}
  else if(++depth>128)return false;
 }
 return false;
}
inline void Utf8(string &out,uint32_t c){
 if(c==0xa0){out+=' ';return;}
 if(c<32||c==127||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return;
 if(c<0x80)out+=char(c);
 else if(c<0x800){out+=char(0xc0|(c>>6));out+=char(0x80|(c&63));}
 else if(c<0x10000){out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
 else{out+=char(0xf0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
}
inline bool Entity(const string &e,uint32_t &value){
 const struct {const char *name;uint32_t code;} names[]={
  {"amp",38},{"lt",60},{"gt",62},{"quot",34},{"apos",39},{"nbsp",32},
  {"lsquo",0x2018},{"rsquo",0x2019},{"ldquo",0x201c},{"rdquo",0x201d},
  {"mdash",0x2014},{"ndash",0x2013},{"hellip",0x2026},{"laquo",0xab},{"raquo",0xbb}
 };
 for(const auto &n:names)if(e==n.name){value=n.code;return true;}
 if(e.empty()||e[0]!='#')return false;
 size_t i=1;unsigned base=10;
 if(i<e.size()&&(e[i]=='x'||e[i]=='X')){base=16;++i;}
 if(i==e.size())return false;
 value=0;
 for(;i<e.size();++i){
  char c=e[i];unsigned digit=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:99;
  if(digit>=base||value>(0x10ffff-digit)/base)return false;
  value=value*base+digit;
 }
 return true;
}
inline string Decode(const string &s){
 string out;
 for(size_t i=0;i<s.size();++i){
  if(s[i]=='&'){
   size_t end=s.find(';',i+1);uint32_t value=0;
   if(end!=string::npos&&end-i<=16&&Entity(s.substr(i+1,end-i-1),value)){
    Utf8(out,value);i=end;continue;
   }
  }
  out+=s[i];
 }
 return out;
}
inline void Break(string &out,int count){
 while(!out.empty()&&out.back()==' ')out.pop_back();
 if(out.empty())return;
 size_t n=0;while(n<out.size()&&out[out.size()-1-n]=='\n')++n;
 while(n++<(size_t)count)out+='\n';
}
inline bool HiddenElement(const Token &t){
 string id=Lower(m3::attr(t.raw,"id"));
 string cls=Lower(m3::attr(t.raw,"class"));
 const string style=Lower(m3::attr(t.raw,"style"));
 return id=="ads"||id=="ad"||m3::starts(id,"ad-")||m3::starts(id,"ads-")||m3::starts(id,"ads_")||
  cls.find("adsbygoogle")!=string::npos||cls.find("ads-holder")!=string::npos||
  cls.find("ads-container")!=string::npos||HasClass(t.raw,"hidden")||
  style.find("display:none")!=string::npos||style.find("display: none")!=string::npos;
}
inline string Plain(const string &html,bool paragraphs){
 string out;size_t pos=0;Token t;bool pendingSpace=false;
 while(Next(html,pos,t)){
  if(t.tag){
   if(!t.close&&!t.self&&(t.name=="div"||t.name=="span"||t.name=="p")&&HiddenElement(t)){
    Region hidden;if(!Inner(html,t,pos,hidden))return "";continue;
   }
   if(t.name=="br"||t.name=="p"||t.name=="div"||t.name=="blockquote"||t.name=="li"||t.name=="h2"||t.name=="h3"){
    if(paragraphs){Break(out,t.name=="br"?1:2);pendingSpace=false;}
    else pendingSpace=true;
   }
   continue;
  }
  const string str=Decode(html.substr(t.begin,t.end-t.begin));
  for(unsigned char c:str){
   if(std::isspace(c)){pendingSpace=true;continue;}
   if(c<32||c==127)continue;
   if(pendingSpace&&!out.empty()&&out.back()!='\n')out+=' ';
   pendingSpace=false;out+=char(c);
   if(out.size()>kMaxChapter)return "";
  }
 }
 while(!out.empty()&&(out.back()==' '||out.back()=='\n'))out.pop_back();
 return out;
}
struct Entry {string id,title;};
using Entries=vector<Entry>;
inline void Add(Entries &out,const string &id,string title){
 if(id.empty()||out.size()>=250||std::any_of(out.begin(),out.end(),[&](const Entry &v){return v.id==id;}))return;
 if(title.empty())title=m3::pretty(id);
 if(title.size()>384)title.resize(384);
 out.push_back({id,title});
}
inline void ReadAnchors(const string &html,Entries &out,const string &series){
 size_t pos=0;Token t;
 while(Next(html,pos,t)&&out.size()<250){
  if(!t.tag||t.close||t.name!="a")continue;
  const string url=m3::attr(t.raw,"href");
  const string id=series.empty()?SeriesId(url):ChapterId(url,series);
  Region r;
  if(!Inner(html,t,pos,r))break;
  if(id.empty())continue;
  string title=Plain(html.substr(r.begin,r.end-r.begin),false);
  if(title.empty())title=m3::attr(t.raw,"title");
  Add(out,id,title);
 }
}
inline Entries Catalog(const string &html){
 Entries out;if(html.empty()||html.size()>kMaxHtml)return out;
 // Prefer the main catalog container; exclude the hot-novels sidebar when
 // the server returns a dedicated list page.
 string scoped;bool hasScope=false;size_t pos=0;Token t;
 while(Next(html,pos,t)){
  if(!t.tag||t.close||m3::attr(t.raw,"id")!="list-page")continue;
  hasScope=true;
  Region range;if(Inner(html,t,pos,range))scoped=html.substr(range.begin,range.end-range.begin);
  else return out;
  break;
 }
 const string &page=hasScope?scoped:html;
 pos=0;
 while(Next(page,pos,t)&&out.size()<250){
  if(!t.tag||t.close||(t.name!="h3"&&t.name!="h2"&&t.name!="h4")||
     !(HasClass(t.raw,"novel-title")||HasClass(t.raw,"truyen-title")||HasClass(t.raw,"book-title")))continue;
  Region r;if(!Inner(page,t,pos,r))break;
  ReadAnchors(page.substr(r.begin,r.end-r.begin),out,"");
 }
 // If the site changes title classes, accept plain title headings only in a
 // recognized list container, not arbitrary links from a denial/error page.
 if(out.empty()&&!scoped.empty()){
  pos=0;
  while(Next(page,pos,t)&&out.size()<250){
   if(!t.tag||t.close||(t.name!="h2"&&t.name!="h3"&&t.name!="h4"))continue;
   Region r;if(!Inner(page,t,pos,r))break;
   ReadAnchors(page.substr(r.begin,r.end-r.begin),out,"");
  }
 }
 return out;
}
inline Entries Chapters(const string &html,const string &series){
 Entries out;if(!Slug(series)||html.empty()||html.size()>kMaxHtml)return out;
 size_t pos=0;Token t;
 while(Next(html,pos,t)&&out.size()<250){
  if(!t.tag||t.close||(t.name!="ul"&&t.name!="div")||!HasClass(t.raw,"list-chapter"))continue;
  Region r;if(!Inner(html,t,pos,r))break;
  ReadAnchors(html.substr(r.begin,r.end-r.begin),out,series);
 }
 // Some layouts put chapter links directly in the containing list div.
 // Restrict the fallback to that exact container, never the latest list.
 if(out.empty()){
  pos=0;
  while(Next(html,pos,t)){
   if(!t.tag||t.close||m3::attr(t.raw,"id")!="list-chapter")continue;
   Region r;if(Inner(html,t,pos,r))ReadAnchors(html.substr(r.begin,r.end-r.begin),out,series);
   break;
  }
 }
 return out;
}
inline int PageNumber(const string &url){
 const size_t query=url.find('?');if(query==string::npos)return 0;
 size_t p=query+1;
 while(p<url.size()){
  size_t end=url.find_first_of("&#",p);
  string token=url.substr(p,end==string::npos?end:end-p);
  if(m3::starts(token,"page=")){
   string n=token.substr(5);
   if(n.empty()||n.size()>5||n.find_first_not_of("0123456789")!=string::npos)return 0;
   int v=std::atoi(n.c_str());return v>=1&&v<=10000?v:0;
  }
  if(end==string::npos||url[end]=='#')break;
  p=end+1;
 }
 return 0;
}
inline int LastPage(const string &html,const string &path,int current){
 int result=current;if(html.size()>kMaxHtml)return result;
 size_t pos=0;Token t;
 while(Next(html,pos,t)){
  if(!t.tag||t.close||t.name!="a")continue;
  string url=m3::attr(t.raw,"href");
  if(m3::starts(url,"?"))url=path+url;
  if(Path(url)!=path)continue;
  int p=PageNumber(url);if(p>result)result=p;
 }
 return result;
}
inline bool ChapterText(const string &html,string &out){
 out.clear();if(html.empty()||html.size()>kMaxHtml)return false;
 size_t pos=0;Token t;
 while(Next(html,pos,t)){
  if(!t.tag||t.close||t.name!="div"||m3::attr(t.raw,"id")!="chapter-content")continue;
  Region r;if(!Inner(html,t,pos,r))return false;
  out=Plain(html.substr(r.begin,r.end-r.begin),true);
  return !out.empty()&&out.size()<=kMaxChapter;
 }
 return false;
}
}
