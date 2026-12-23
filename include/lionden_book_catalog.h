#pragma once
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>
#include <utility>
#include <expat.h>

namespace lionden_books {
using std::string;
constexpr size_t kMaxFeed = 2 * 1024 * 1024;
constexpr size_t kMaxDownload = 64 * 1024 * 1024;
inline bool Starts(const string &s,const string &p){return s.compare(0,p.size(),p)==0;}
inline string Trim(string s){
 size_t start=s.find_first_not_of(" \t\r\n"),end=s.find_last_not_of(" \t\r\n");
 return start==string::npos?"":s.substr(start,end-start+1);
}
inline string TrustedUrl(string s) {
 const string host="https://www.gutenberg.org";
 if(Starts(s,"http://www.gutenberg.org/"))s=host+s.substr(sizeof("http://www.gutenberg.org")-1);
 else if(Starts(s,"http://gutenberg.org/"))s=host+s.substr(sizeof("http://gutenberg.org")-1);
 else if(Starts(s,"https://gutenberg.org/"))s=host+s.substr(sizeof("https://gutenberg.org")-1);
 else if(Starts(s,"/")&&!Starts(s,"//"))s=host+s;
 if(!Starts(s,host+"/")||s.size()>1024||s.find_first_of("\r\n\t \\#")!=string::npos||
    s.find("..")!=string::npos)return "";
 return s;
}
inline string Id(const string &value){
 // Search entries use a URL; acquisition feeds can use a versioned URN
 // such as urn:gutenberg:1234:3 for the same book's alternate formats.
 string raw=Trim(value);
 if(Starts(raw,"urn:gutenberg:")){
  string part=raw.substr(sizeof("urn:gutenberg:")-1);
  size_t end=part.find(':');string id=part.substr(0,end);
  if(id.empty()||id[0]=='0'||id.size()>9||id.find_first_not_of("0123456789")!=string::npos)return "";
  if(end!=string::npos){
   string version=part.substr(end+1);
   if(version.empty()||version.size()>9||version.find_first_not_of("0123456789")!=string::npos)return "";
  }
  return id;
 }
 string s=TrustedUrl(raw),prefix="https://www.gutenberg.org/ebooks/";
 if(!Starts(s,prefix))return "";
 s=s.substr(prefix.size());size_t end=s.find_first_not_of("0123456789");
 string id=s.substr(0,end);
 if(id.empty()||id[0]=='0'||id.size()>9)return "";
 if(end!=string::npos&&s.substr(end)!=".opds")return "";
 return id;
}
inline string EncodeQuery(const string &s){
 static const char hex[]="0123456789ABCDEF";
 string out;
 for(unsigned char c:s){
  if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')out+=char(c);
  else{out+='%';out+=hex[c>>4];out+=hex[c&15];}
 }
 return out;
}
inline string SearchUrl(const string &q){return "https://www.gutenberg.org/ebooks/search.opds/?sort_order=downloads&start_index=1&query="+EncodeQuery(q);}
inline string DetailUrl(const string &id){return "https://www.gutenberg.org/ebooks/"+id+".opds";}
inline string LocalFile(const string &id){return "gutenberg-"+id+".epub";}
inline string LocalId(const string &file){
 if(!Starts(file,"gutenberg-")||file.size()<16||file.substr(file.size()-5)!=".epub")return "";
 return Id(DetailUrl(file.substr(10,file.size()-15)));
}
inline string SafeLabel(string s){
 for(char &c:s)if((unsigned char)c<32||c=='/'||c=='\\'||c==':')c=' ';
 return Trim(s);
}
struct Entry {string id,title,author,epub;};
struct Feed {std::vector<Entry> entries;string next;};
inline string LocalName(const char *n){const char *p=std::strrchr(n,':');return p?p+1:n;}
inline string Attr(const XML_Char **attrs,const char *name){
 for(;attrs&&attrs[0];attrs+=2)if(std::strcmp(attrs[0],name)==0)return attrs[1];
 return "";
}
struct Parser {
 XML_Parser parser=nullptr;
 Feed feed;
 Entry item;
 string rawId,authorFallback,field;
 int depth=0,entryDepth=0,authorDepth=0,fieldDepth=0;
 bool root=false;
 static void XMLCALL Start(void *user,const XML_Char *name,const XML_Char **attrs){
  Parser &p=*static_cast<Parser*>(user);
  string n=LocalName(name);
  if(++p.depth>32){XML_StopParser(p.parser,XML_FALSE);return;}
  if(p.depth==1)p.root=n=="feed"||n=="entry";
  if(n=="entry"&&!p.entryDepth){p.entryDepth=p.depth;p.item=Entry();p.rawId.clear();p.authorFallback.clear();}
  if(p.entryDepth){
   if(p.depth==p.entryDepth+1&&n=="author")p.authorDepth=p.depth;
   if((p.depth==p.entryDepth+1&&(n=="id"||n=="title"||n=="content"))||
      (p.authorDepth&&p.depth==p.authorDepth+1&&n=="name")){
    p.field=n;p.fieldDepth=p.depth;
   }
   if(n=="link"&&p.depth==p.entryDepth+1){
    string rel=Attr(attrs,"rel"),type=Attr(attrs,"type"),url=TrustedUrl(Attr(attrs,"href"));
    if(p.item.epub.empty()&&!url.empty()&&(Starts(rel,"http://opds-spec.org/acquisition")||Starts(rel,"https://opds-spec.org/acquisition"))&&Starts(type,"application/epub+zip"))
     p.item.epub=url;
   }
  }else if(p.depth==2&&n=="link"&&Attr(attrs,"rel")=="next"){
   string url=TrustedUrl(Attr(attrs,"href"));
   if(Starts(url,"https://www.gutenberg.org/ebooks/search.opds"))p.feed.next=url;
  }
 }
 static void XMLCALL Text(void *user,const XML_Char *s,int len){
  Parser &p=*static_cast<Parser*>(user);
  if(!p.fieldDepth||len<=0)return;
  string *dest=p.field=="id"?&p.rawId:p.field=="title"?&p.item.title:p.field=="name"?&p.item.author:&p.authorFallback;
  if(dest->size()<512)dest->append(s,std::min<size_t>(len,512-dest->size()));
 }
 static void XMLCALL End(void *user,const XML_Char*){
  Parser &p=*static_cast<Parser*>(user);
  if(p.depth==p.fieldDepth){p.field.clear();p.fieldDepth=0;}
  if(p.depth==p.authorDepth)p.authorDepth=0;
  if(p.depth==p.entryDepth){
   p.item.id=Id(p.rawId);p.item.title=Trim(p.item.title);
   p.item.author=Trim(p.item.author.empty()?p.authorFallback:p.item.author);
   if(!p.item.id.empty()&&!p.item.title.empty()){
    auto existing=std::find_if(p.feed.entries.begin(),p.feed.entries.end(),[&](const Entry &e){return e.id==p.item.id;});
    if(existing==p.feed.entries.end()){
     if(p.feed.entries.size()<100)p.feed.entries.push_back(p.item);
    }else if(existing->epub.empty()&&!p.item.epub.empty())existing->epub=p.item.epub;
   }
   p.entryDepth=0;
  }
  --p.depth;
 }
 static void XMLCALL Doctype(void *user,const XML_Char*,const XML_Char*,const XML_Char*,int){
  XML_StopParser(static_cast<Parser*>(user)->parser,XML_FALSE);
 }
};
inline bool Parse(const string &xml,Feed &out){
 out=Feed();
 if(xml.empty()||xml.size()>kMaxFeed)return false;
 Parser p;p.parser=XML_ParserCreate(nullptr);
 if(!p.parser)return false;
 XML_SetUserData(p.parser,&p);
 XML_SetElementHandler(p.parser,Parser::Start,Parser::End);
 XML_SetCharacterDataHandler(p.parser,Parser::Text);
 XML_SetStartDoctypeDeclHandler(p.parser,Parser::Doctype);
 bool ok=XML_Parse(p.parser,xml.data(),static_cast<int>(xml.size()),XML_TRUE)==XML_STATUS_OK&&p.root;
 XML_ParserFree(p.parser);
 if(ok)out=std::move(p.feed);
 return ok;
}
}
