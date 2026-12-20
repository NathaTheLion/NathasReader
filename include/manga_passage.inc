bool expand15(const List&fresh){
 if(session.pos<0||session.pos>=(int)session.chapters.size())return false;
 string here=session.chapters[session.pos];
 auto it=find(fresh.begin(),fresh.end(),here);
 if(it==fresh.end())return false;
 if(session.single)session.returnHome=true;
 session.pos=(int)(it-fresh.begin());session.chapters=fresh;session.single=false;
 return true;
}
void bind15(const string &target){
 legacyParent15.clear();
 auto &p=passage15();p.enabled=false;p.edge=0;
 if(target.empty())return;
 if(manga_online::IsVirtual(target)){
  p.enabled=!session.chapters.empty()&&session.pos>=0&&session.pos<(int)session.chapters.size();
  return;
 }
 string parent=owner(target);
 if(!series(parent,base(parent)))return;
 if(!session.single&&session.parent==parent&&session.pos>=0&&session.pos<(int)session.chapters.size()&&
    filename(parent,session.chapters[session.pos])==target){p.enabled=true;return;}
 legacyParent15=parent;p.enabled=true;
 auto disk=load("index15"+idof(parent));
 if(disk.size()<2||disk.front()!=parent)return;
 List chapters;int pos=-1;
 for(size_t i=1;i<disk.size();++i){
  auto &url=disk[i];
  if(url.find_first_of("'\\\"")!=string::npos||url.find("..")!=string::npos)return;
  auto parsed=links("<a href='"+url+"'>",base(parent),parent);
  if(parsed.size()!=1||parsed.front()!=url)return;
  if(filename(parent,url)==target)pos=(int)chapters.size();
  chapters.push_back(url);
 }
 if(pos<0)return;
 legacyParent15.clear();session.parent=parent;session.pos=pos;session.chapters=move(chapters);
 session.single=false;session.direct=false;p.enabled=true;
}
int tick15(){
 auto &pass=passage15();auto &shown=shown12();auto &a=adjacent15;
 if(!pass.enabled||shown.page<0)return 0;
 if(!legacyParent15.empty()){
  if(!pass.edge)return 0;
  string html;cancel=false;
  display("Buscando capitulos",{},0,"B  Cancelar",nameOf(legacyParent15));
  if(a.net.get(legacyParent15,html)){
   auto index=links(html,base(legacyParent15),legacyParent15);
   for(size_t i=0;i<index.size();++i){
    if(filename(legacyParent15,index[i])!=shown.file)continue;
    session.parent=legacyParent15;session.pos=(int)i;session.chapters=index;
    session.single=false;session.returnHome=true;legacyParent15.clear();
    index.insert(index.begin(),session.parent);save("index15"+idof(session.parent),index);
    break;
   }
  }
  if(!legacyParent15.empty()){
   pass.edge=0;if(!cancel)notice("Falta el indice de esta serie.");cancel=false;return -1;
  }
 }
 if(session.chapters.empty()){pass.edge=0;return 0;}
 int step=pass.edge;pass.edge=0;u64 navStart=step?osGetTime():0;
 bool online=starts(shown.file,"Online - ");
 string url,html;
 int dir=direction16(shown.page,shown.count);
 int target=session.pos+dir;
 bool near=dir&&target>=0&&target<(int)session.chapters.size();
 // A forward approach takes priority over an old backward transfer.
 if(!step&&near&&dir>0&&!session.single&&a.handle&&
    a.active!=session.chapters[target]&&!(a.active==a.imageUrl&&a.prepared==session.chapters[target])){
  a.cancelRequest();a.attempt.clear();a.lastPage=-1;
 }
 bool updated=a.poll(url,html);
 if(step&&!updated&&a.handle){
  int dest=session.pos+step;
  bool useful=session.single?a.active==session.parent:
    dest>=0&&dest<(int)session.chapters.size()&&
    (a.active==session.chapters[dest]||(a.prepared==session.chapters[dest]&&a.images16.empty()));
  // Give an almost complete first page a short chance to finish.
  if(useful){
   u64 begin=osGetTime();
   for(int frame=0;frame<24&&!updated&&a.handle&&osGetTime()-begin<400;++frame){
    gspWaitForVBlank();hidScanInput();
    if(hidKeysDown()&KEY_B){audit19::cancel("neighbor_wait_cancel");return -1;}
    updated=a.poll(url,html);
   }
  }
 }
 if(updated){
  if(url==a.imageUrl){
   if(!html.empty())a.images16[url].swap(html);
  }else if(url==session.parent){
   if(!html.empty())expand15(links(html,base(url),url));
  }else if(!html.empty()){
   auto list=pages(move(html),base(url));
   if(!list.empty()&&list.size()<=policy::kMaxPages){
    a.prepared=url;a.urls=move(list);a.stamp=osGetTime();
    a.images16.clear();a.cursor=0;a.imageUrl.clear();
    a.reverse=session.pos>0&&session.chapters[session.pos-1]==url;
   }
  }
 }
 if(!step){
  if(!online)return 0;
  if(session.single){a.start(session.parent);return 0;}
  target=session.pos+dir;
  if(!dir||target<0||target>=(int)session.chapters.size())return 0;
  const auto &next=session.chapters[target];
  if(a.prepared==next&&osGetTime()-a.stamp<300000){
   if(!a.handle)a.schedule();
   return 0;
  }
  if(a.handle||(!updated&&a.lastPage==shown.page))return 0;
  a.lastPage=shown.page;
  if(!exists(filename(session.parent,next))){
   if(a.prepared==next){a.prepared.clear();a.attempt.clear();a.images16.clear();}
   metric("neighbor_begin",next,osGetTime());a.start(next);
  }
  return 0;
 }
 cancel=false;a.cancelRequest();
 if(session.single){
  display("Buscando capitulos",{},0,"B  Cancelar",nameOf(session.parent));
  if(!a.net.get(session.parent,html)||!expand15(links(html,base(session.parent),session.parent))){
   if(!cancel)notice("No se pudo identificar el capitulo.");
   cancel=false;return -1;
  }
 }
 const int dest=session.pos+step;
 if(dest<0||dest>=(int)session.chapters.size()){
  notice(step>0?"Fin de los capitulos disponibles":"Primer capitulo");return -1;
 }
 const string next=session.chapters[dest];
 string file=filename(session.parent,next);
 if(exists(file)){
  remember(file,session.parent);autoTarget15=file;
  audit19::eventf("neighbor_local_open",shown.page,"file_id=%08x reason=downloaded",audit19::urlId(file));
 }else{
  display("Cap. "+num(next),{},0,"B  Cancelar",nameOf(session.parent));
  List urls;
  const bool fromPrepared=a.prepared==next&&osGetTime()-a.stamp<300000;
  if(fromPrepared)urls=move(a.urls);
  else if(session.lastChapter==next&&osGetTime()-session.fetchedAt<90000){urls=session.lastPages;audit19::eventf("neighbor_index",0,"source=session pages=%d",(int)urls.size());}
  if(urls.empty()&&a.net.get(next,html))urls=pages(move(html),base(next));
  if(urls.empty()||urls.size()>policy::kMaxPages){
   if(!cancel){audit19::eventf("neighbor_failure",0,"reason=%s",urls.empty()?"no_pages":"too_many_pages");notice("No se pudo abrir el capitulo.");}
   cancel=false;return -1;
  }
  session.lastChapter=next;session.lastPages=urls;session.fetchedAt=osGetTime();
  file="Online - "+file;
  manga_online::Prepare(file,next,urls);
  int hits=0;
  if(a.prepared==next)for(auto &item:a.images16){
   if(manga_online::Prime15(next,item.first,item.second)){++hits;audit19::eventf("neighbor_cached",0,"url_id=%08x bytes=%lu",audit19::urlId(item.first),(unsigned long)item.second.size());}
   string().swap(item.second);
  }
  metric(("neighbor_hits_"+to_string(hits)).c_str(),next,osGetTime());
  autoTarget15=string(manga_online::Folder())+"/"+file;
  audit19::chapter(step>0?"next_chapter":"prev_chapter",step,session.pos,dest,shown.page,audit19::urlId(next),osGetTime()-navStart,("prepared="+to_string(fromPrepared?1:0)+" hits="+to_string(hits)).c_str());
 }
 audit19::begin(step>0?"neighbor_next":"neighbor_prev");
 session.pos=dest;session.direct=false;session.single=false;
 pass.fast16=true;pass.entry=step;pass.restoreZoom=pass.zoom;pass.enabled=false;
 return 1;
}
