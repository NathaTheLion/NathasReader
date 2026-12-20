// One bounded repair pass, never auto-select the first entry of a refreshed list.
string seriesKey(const string&);
extern List results;
string number21(const string &url){
 string n=num(url);
 if(n.empty()||n.size()>18||n.find_first_not_of("0123456789.")!=string::npos||
    n.front()=='.'||n.back()=='.'||count(n.begin(),n.end(),'.')>1)return "";
 if(n.find('.')!=string::npos){
  while(n.back()=='0')n.pop_back();
  if(n.back()=='.')n.pop_back();
 }
 while(n.size()>1&&n[0]=='0'&&n[1]!='.')n.erase(0,1);
 return n;
}
struct Repair21 {string parent,chapter; List chapters,urls; int pos=-1;};
string alternate21(const string &parent,const List &known){
 const auto key=seriesKey(parent);if(key.empty())return "";
 string found;
 for(const auto &u:known)if(base(u)!=base(parent)&&seriesKey(u)==key){
  if(!found.empty()&&found!=u)return "";
  found=u;
 }
 return found;
}
string identity22(string key){
 if(key=="takopi-s-original-sin"||key=="takopis-original-sin"||
    key=="takopii-no-genzai"||key=="takopi-no-genzai")return "takopi";
 return key;
}
template<class Client>
string discover22(Client &net,const string &parent,u64 end){
 const string b=base(parent)==K?P:K;
 const string key=identity22(seriesKey(parent));
 if(key.empty()||cancel||stop||remaining20(end,osGetTime())<350)return "";
 string q,html,finalUrl;
 for(unsigned char c:key){
  if(isalnum(c))q+=c;
  else if(!q.empty()&&(q.size()<3||q.substr(q.size()-3)!="%20"))q+="%20";
 }
 if(q.empty())return "";
 audit19::eventf("fallback_search",-1,"provider=%c",b==K?'K':'P');
 if(!net.get(b+(b==K?"/page/1?search="+q+"&search_by=m_name":"/search?q="+q),html,"",&finalUrl,9L,end))return "";
 if(!finalUrl.empty()&&finalUrl.back()=='/')finalUrl.pop_back();
 string found;
 for(const auto &candidate:series(finalUrl,b)?List{finalUrl}:links(html,b)){
  if(identity22(seriesKey(candidate))!=key)continue;
  if(!found.empty()&&found!=candidate)return "";
  found=candidate;
 }
 return found;
}
template<class Client>
bool repair21(Client &net,const string &parent,const string &old,const Progress12 &saved,
              u64 deadline,const List &known,Repair21 &out,bool offline=false,bool offerRestart=false){
 const string wanted=number21(old);
 if(wanted.empty()||!series(parent,base(parent)))return false;
 string alt=alternate21(parent,known);
 int same=0;
 if(alt.empty())for(const auto &item:known)
  if(base(item)!=base(parent)&&seriesKey(item)==seriesKey(parent))++same;
 for(int pass=offline?1:0;pass<2;++pass){
  if(pass&&alt.empty()&&!same)alt=discover22(net,parent,deadline);
  const string &u=pass?alt:parent;
  if(u.empty()||cancel||stop||remaining20(deadline,osGetTime())<350)break;
  const u64 end=(!pass)?min<u64>(deadline,osGetTime()+2000):deadline;
  string html;
  audit19::eventf("repair_series",saved.page,"provider=%c chapter=%s alt=%d",base(u)==K?'K':'P',wanted.c_str(),pass);
  if(!net.get(u,html,"",nullptr,9L,end))continue;
  auto list=links(html,base(u),u);int match=-1;
  for(size_t i=0;i<list.size();++i)if(number21(list[i])==wanted){
   if(match!=-1){match=-2;break;}match=(int)i;
  }
  if(match<0||stop||cancel)continue;
  string next=list[match];
  if(next==old)continue;
  if(remaining20(end,osGetTime())<250||!net.get(next,html,"",nullptr,9L,end))continue;
  auto imgs=pages(move(html),base(u));
  if(cancel||stop||imgs.empty()||imgs.size()>policy::kMaxPages)continue;
  if(saved.page>=0&&!(pass&&saved.page==0)&&!usableBookmark19(saved.page,saved.count,(int)imgs.size())){
   audit19::eventf("repair_count_mismatch",saved.page,"old=%d new=%d",saved.count,(int)imgs.size());
   if(!pass||!offerRestart)continue;
  }
  if(pass||next!=old){
   auto own=readProgress("Online - "+filename(u,next));
   if(own.page>=0&&(own.page!=saved.page||own.count!=saved.count))continue;
  }
  out.parent=u;out.chapter=next;out.chapters=move(list);out.urls=move(imgs);out.pos=match;
  audit19::eventf("repair_ok",saved.page,"provider=%c chapter=%s alt=%d",base(u)==K?'K':'P',wanted.c_str(),pass);
  return true;
 }
 return false;
}
