// Manga3DS, adapted from manga-cli 0.8.3, MIT (LICENSES/MANGA-CLI.txt).
#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <set>
#include <cctype>
#include <cstdlib>
namespace m3 {
using namespace std;
typedef vector<string> List;
const string K="https://mangakatana.com", P="https://mangapill.com";
inline bool starts(const string&s,const string&p){return s.compare(0,p.size(),p)==0;}
inline string base(const string&u){return starts(u,K+"/")?K:P;}
inline string last(const string&s){return s.substr(s.rfind('/')+1);}
inline string pretty(string s){replace(s.begin(),s.end(),'-',' ');return s;}
inline string num(const string&u){
 string s=last(u);
 auto p=s.rfind("-chapter-");
 if(p!=string::npos)return s.substr(p+9);
 if(base(u)==K && starts(s,"c"))return s.substr(1);
 return s;
}
inline void sub(string &s,string a,string b){
 size_t i=0;while((i=s.find(a,i))!=string::npos){s.replace(i,a.size(),b);i+=b.size();}
}
inline bool htmlSpace(char c){return c==' '||c=='\t'||c=='\r'||c=='\n'||c=='\f';}
inline bool asciiIeq(char a,char b){return tolower((unsigned char)a)==tolower((unsigned char)b);}
inline bool startsI(const string&t,size_t at,const string&name){
 if(at+name.size()>t.size())return false;
 for(size_t k=0;k<name.size();k++)if(!asciiIeq(t[at+k],name[k]))return false;
 return true;
}
// Find an HTML attribute by name with whitespace-tolerant syntax, any attribute
// order and simple entity decoding. Names are matched case-insensitively and
// must start at a tag/attribute boundary, so "src" never matches "data-src".
inline string attr(const string&t,string name){
 if(name.empty())return "";
 size_t at=0;
 while(at<t.size()){
  while(at<t.size()&&tolower((unsigned char)t[at])!=tolower((unsigned char)name[0]))at++;
  if(at>=t.size())return "";
  const bool boundary=at==0||htmlSpace(t[at-1])||t[at-1]=='<';
  if(!boundary||!startsI(t,at,name)){at++;continue;}
  size_t j=at+name.size();
  while(j<t.size()&&htmlSpace(t[j]))j++;
  if(j>=t.size()||t[j]!='='){at=j;continue;}
  j++;
  while(j<t.size()&&htmlSpace(t[j]))j++;
  if(j>=t.size()||(t[j]!='\''&&t[j]!='"')){at=j;continue;}
  const char q=t[j++];
  const size_t end=t.find(q,j);
  if(end==string::npos)return "";
  string v=t.substr(j,end-j);
  sub(v,"&quot;","\"");sub(v,"&#039;","'");sub(v,"&#39;","'");
  sub(v,"&lt;","<");sub(v,"&gt;",">");sub(v,"&amp;","&");
  return v;
 }
 return "";
}
// Locate the '>' ending a tag while ignoring quoted attribute values.
inline size_t tagEnd(const string&html,size_t from){
 char quote=0;
 for(size_t i=from;i<html.size();i++){
  const char c=html[i];
  if(quote){if(c==quote)quote=0;}
  else if(c=='"'||c=='\'')quote=c;
  else if(c=='>')return i;
 }
 return string::npos;
}
inline bool series(string u,string b){
 if(!starts(u,b+"/manga/")||u.size()>480)return false;
 string s=u.substr(b.size()+7);
 if(s.empty()||s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/%%")!=string::npos)return false;
 if(b==K)return s.find('/')==string::npos&&s.find('.')!=string::npos;
 return isdigit((unsigned char)s[0])&&count(s.begin(),s.end(),'/')==1;
}
inline List links(const string&html,string b,string parent=""){
 List out;set<string>seen;
 size_t i=0;
 while((i=html.find("href",i))!=string::npos && out.size()<4000){
  const size_t start=i;
  i+=4;
  if(start>0&&!htmlSpace(html[start-1])&&html[start-1]!='<')continue;
  while(i<html.size()&&htmlSpace(html[i]))i++;
  if(i>=html.size()||html[i]!='=')continue;
  i++;
  while(i<html.size()&&htmlSpace(html[i]))i++;
  if(i>=html.size())break;
  char q=html[i];if(q!='"'&&q!='\'')continue;
  i++;
  auto j=html.find(q,i);if(j==string::npos)break;
  string u=html.substr(i,j-i);i=j+1;
  if(starts(u,"/"))u=b+u;
  if(!u.empty()&&u.back()=='/')u.pop_back();
  if(u.size()>512||u.find_first_of("\t\r\n?# ")!=string::npos)continue;
  bool ok=parent.empty()?series(u,b):b==P?starts(u,P+"/chapters/"+parent.substr(P.size()+7,parent.find('/',P.size()+7)-P.size()-7)+"-"):starts(u,parent+"/c")&&u.size()>parent.size()+2&&isdigit((unsigned char)u[parent.size()+2]);
  if(ok&&seen.insert(u).second)out.push_back(u);
 }
 if(!parent.empty())stable_sort(out.begin(),out.end(),[](const string&a,const string&b){return atof(num(a).c_str())<atof(num(b).c_str());});
 return out;
}
inline List pages(string html,string b){
 List v;set<string>seen;
 auto add=[&](string u){
  if(starts(u,"//"))u="https:"+u;
  if(starts(u,"/"))u=b+u;
  if(starts(u,"https://")&&u.size()<2048&&u.find_first_of("\r\n\t ")==string::npos&&seen.insert(u).second)v.push_back(u);
 };
 size_t i=0;
 if(b==P){
  while((i=html.find("<img",i))!=string::npos){
   auto j=tagEnd(html,i);if(j==string::npos)break;
   string t=html.substr(i,j-i);i=j+1;
   if(attr(t,"class").find("js-page")==string::npos&&attr(t,"alt").find("Page ")==string::npos)continue;
   string u;
   for(auto key:{"data-src","data-original","data-lazy-src","data-url","data-echo","src"}){u=attr(t,key);if(!u.empty())break;}
   if(u.empty()){
    string srcset=attr(t,"data-srcset");if(srcset.empty())srcset=attr(t,"srcset");
    const size_t comma=srcset.find_first_of(", ");u=srcset.substr(0,comma);
   }
   add(u);
  }
 }else{
  sub(html,"\\/","/");sub(html,"\\u002F","/");sub(html,"\\u002f","/");
  i=html.find("thzq");if(i==string::npos)return v;
  i=html.find('[',i);if(i==string::npos)return v;
  auto end=html.find(']',i);if(end==string::npos)return v;
  while((i=html.find_first_of("\"'",i))<end){
   auto j=html.find(html[i],i+1);if(j>=end)break;
   add(html.substr(i+1,j-i-1));i=j+1;
  }
 }
 return v;
}
}
