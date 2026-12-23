// Manga3DS browsing, based on the tab and shelf layout of Ani3DS (GPLv3).
List results;
// Only group unambiguous exact slugs across providers in the view.
// The original URLs, local files and per-provider bookmarks stay independent.
string seriesKey(const string&u){
 if(!series(u,base(u)))return "";
 string slug=last(u);
 if(base(u)==K)slug.resize(slug.rfind('.'));
 for(char &c:slug)c=tolower((unsigned char)c);
 return slug;
}
List groupedHistory(const List&raw,map<string,string>&alternates){
 map<string,List> groups;
 for(const auto &u:raw){
  string key=seriesKey(u);
  if(!key.empty())groups[key].push_back(u);
 }
 List out;
 alternates.clear();
 for(const auto &u:raw){
  const auto &g=groups[seriesKey(u)];
  if(g.size()==2 && base(g.front())!=base(g.back())){
   if(u==g.back())continue;
   alternates[u]=g.back();
  }
  out.push_back(u);
 }
 return out;
}
template<class Client>
List fetchSeries(Client&net,string &u,string &html,const string &alternate){
 const u64 start=osGetTime(),deadline=start+12000;
 for(int i=0;i<2;++i){
  if(cancel||stop)break;
  if(i)switching23(base(u));
  string candidate=i?alternate:u;
  if(i&&candidate.empty())candidate=discover22(net,u,deadline);
  if(candidate.empty()||cancel||stop)break;
  if(!net.get(candidate,html,"",nullptr,9L,i?deadline:start+budget23(base(u),start))){
   if(!cancel&&!stop)health23(base(candidate),false,osGetTime());
   continue;
  }
  auto chapters=links(html,base(candidate),candidate);
  if(!chapters.empty()){health23(base(candidate),true,osGetTime());u=candidate;return chapters;}
  err="Sin capitulos disponibles.";
 }
 return {};
}
bool validDirect(const string&u,const List&mark){
 if(mark.size()!=3||mark[0]!=u||!series(u,base(u))||mark[2].find_first_of("'\"")!=string::npos||mark[2].find("..")!=string::npos)return false;
 auto v=links("<a href='"+mark[2]+"'>",base(u),u);
 return v.size()==1&&v.front()==mark[2]&&filename(u,mark[2])==mark[1];
}
int match12(const string &u,const List&chapters,const List&mark){
 if(mark.size()<2||mark[0]!=u)return -1;
 for(size_t i=0;i<chapters.size();++i)if(filename(u,chapters[i])==mark[1])return i;
 auto start=mark[1].rfind(" - "),end=mark[1].rfind(' ');
 if(start==string::npos||end<=start+3||end==string::npos)return -1;
 string number=mark[1].substr(start+3,end-start-3);
 if(number.find_first_not_of("0123456789.")!=string::npos)return -1;
 int index=-1;
 for(size_t i=0;i<chapters.size();++i)if(num(chapters[i])==number){if(index>=0)return -1;index=i;}
 return index;
}
int resumeIndex(const string &u,const List &chapters,const List &mark){return max(0,match12(u,chapters,mark));}
List history12(map<string,string>&alternates,map<string,string>&locals){
 List view;set<string>seen;locals.clear();
 for(auto &entry:load("history")){
  bool on=series(entry,base(entry));if(!on&&!exists(entry))continue;
  string u=on?entry:owner(entry);
  if(!series(u,base(u)))u=entry;
  if(seen.insert(u).second){view.push_back(u);if(!on)locals[u]=entry;}
 }
 localLabels=locals;progressLabels.clear();return groupedHistory(view,alternates);
}
int cursor[5]={},shelf=0;
string menu(){
 initLanguage();
 Network net;Covers12 loader;
 if(feed.empty())for(auto &u:load("feedP"))if(series(u,P))feed.push_back(u);
 if(feedK.empty())for(auto &u:load("feedK"))if(series(u,K))feedK.push_back(u);
 remove(path("download.part").c_str());hidSetRepeatParameters(20,5);
 List prefs=load("source"),modes={"Auto","MangaKatana","MangaPill"};
 int mode=prefs.empty()?0:min(2,max(0,atoi(prefs[0].c_str())));
 bool dirty=true;set<string> repaired;
 map<string,string> alternates,locals;
 List hist=history12(alternates,locals),saved=load("saved"),files=local();
 while(!stop&&aptMainLoop()){
  cancel=false;
  if(!session.chapters.empty()){
   loader.clear();string s=session.run(net);if(!s.empty()||stop){trimArt(8);return s;}
   saved=load("saved");files=local();hist=history12(alternates,locals);dirty=true;
  }

  vector<List> rows;List heads;
  if(!hist.empty()){rows.push_back(hist);heads.push_back("Seguir leyendo");}
  if(!saved.empty()){rows.push_back(saved);heads.push_back("Guardados");}
  if(!feed.empty()&&mode!=1){rows.push_back(feed);heads.push_back("Novedades / MangaPill");}
  if(!feedK.empty()&&mode!=2){rows.push_back(feedK);heads.push_back("Novedades / MangaKatana");}
  if(rows.empty()){rows.push_back({"Buscar manga"});heads.push_back("Explorar");}
  shelf=min(shelf,(int)rows.size()-1);
  List settings={"Fuente   /   "+modes[mode],"Abrir guardados","Comprobar fuentes",string("Logs de prueba   /   ")+(audit19::logging23()?"ON":"OFF"),"Idioma / Language",envIsHomebrew()?"Salir de LionDen":"Volver a LionDen"};
  List&v=tab==0?rows[shelf]:tab==1?results:tab==2?hist:tab==3?files:settings;
  int &p=cursor[tab];p=max(0,min(p,(int)v.size()-1));
  int first=tab==4?max(0,p-4):tab==0?max(0,p-3):tab==1?p/8*8:p/3*3;
  int rowStart=max(0,shelf-1);
  if(shelf==0)rowStart=0;
  bool refresh=false;
  int warm=first+8;u64 idleSince=osGetTime();
  while(!stop&&aptMainLoop()){
   if(strip.update())dirty=true;
   bool historyTab=tab==2||(tab==0&&shelf==0&&!hist.empty());
   auto &pred=prediction17;
   pred.select(historyTab&&!v.empty()&&!locals.count(v[p])&&series(v[p],base(v[p]))?v[p]:"");
   if(dirty){
    visible.clear();Canvas b(GFX_BOTTOM);b.rect(0,0,320,240,bg);
    string item=v.empty()?"":v[p];
    string desc=tab==4?item:tab==0?heads[shelf]:tab==1?"Resultados":tab==2?"Historial":"Descargas";
    if(item.empty())desc=tab==1?"X  Buscar manga":"Sin capitulos";
    info(tab==4||item=="Buscar manga"?"":item,desc,tab==4?"A Cambiar   B Inicio":tab==3?"Y Eliminar   A Abrir   L/R Pestanas":historyTab?"A Continuar   Y Capitulos   B Atras":"L/R Pestanas   X Buscar   A Abrir   B Atras",envIsHomebrew()?"START Salir":tab==0?"B / START Volver a LionDen":"START Volver a LionDen");
    if(tab==0&&item=="Buscar manga"){
     box(b,10,39,300,30,0x222222,12);
     b.label(21,50,"X",red);b.label(42,50,tr("Buscar manga..."));
     b.label(10,88,tr(mode==1?"MangaKatana":"Novedades / MangaPill"));
     if(mode==1)b.label(10,118,tr("Pulsa X para buscar una serie"),muted);
     else for(int i=0;i<4;i++){box(b,10+i*76,108,68,96,panel);b.rect(10+i*76,211,50,5,0x222222);}
    }else if(tab==0){
     for(int j=rowStart;j<min(rowStart+2,(int)rows.size());j++){
      int y=33+(j-rowStart)*103;
      b.rect(13,y+1,3,10,j==shelf?red:muted);
      b.label(21,y+1,tr(heads[j]),j==shelf?white:muted);
      string count=to_string(rows[j].size());
      b.label(300-Canvas::width(count),y+1,count,muted);
      int a=j==shelf?first:0;
      for(int q=a;q<min(a+4,(int)rows[j].size());q++)cover(b,rows[j][q],16+(q-a)*76,y+17,58,80,j==shelf&&q==p);
     }
    }else if(tab==1){
     box(b,10,37,204,28,0x222222,11);b.label(20,47,"X",red);b.label(42,47,query.empty()?tr("Buscar manga..."):query.substr(0,24));
     box(b,220,37,90,28,0x332917,11);b.label(228,47,"Y Manhwa",white);
     for(int q=first;q<min(first+8,(int)v.size());q++)cover(b,v[q],17+(q%4)*76,72+(q-first)/4*85,55,77,q==p);
    }else{
     for(int q=first;q<min(first+(tab==4?5:3),(int)v.size());q++){
      if(tab==4){
       int y=36+(q-first)*38;
       box(b,11,y,298,34,p==q?0x332917:panel,6);
       if(p==q)b.rect(11,y+5,3,24,red);
       b.label(24,y+10,tr(v[q]));b.label(283,y+10,p==q?"A":">",p==q?red:muted);
       continue;
      }
      int y=38+(q-first)*64;box(b,9,y,302,60,q==p?0x332917:panel);if(q==p)b.rect(9,y+4,3,52,red);
      int x=20;if(tab!=4){cover(b,v[q],16,y+3,39,54);x=62;}
      b.label(x,y+15,(tab==4?v[q]:titleOf(owner(v[q]))).substr(0,30));
      b.label(x,y+35,tab==4?"A  Seleccionar":v[q].substr(v[q].size()>29?v[q].size()-29:0),muted);
     }
    }
    bar(b);present();loader.painted();dirty=false;
   }
   gspWaitForVBlank();hidScanInput();u32 k=hidKeysDown(),r=k|hidKeysDownRepeat();
   if(k&KEY_START){lionden_back();return "";}
   if(k&KEY_B){if(tab==0){lionden_back();return "";}tab=0;dirty=true;break;}
   if(k&(KEY_L|KEY_R)){tab=(tab+((k&KEY_R)?1:4))%5;dirty=true;break;}
   if(tab==3&&(k&KEY_Y)&&!v.empty()){
    loader.clear();string selected=v[p],series=owner(selected);int choice=0;
    int action=pick("Eliminar descarga",{"Cancelar","Eliminar capitulo","Eliminar serie"},choice,"A Seleccionar / B Volver",titleOf(series));
    if(action>0){int confirm=0;if(pick("Confirmar",{"Cancelar","Eliminar"},confirm,"A Seleccionar / B Volver",titleOf(series))==1){
     List raw=load("history");int failed=0;for(const auto &file:files)if(file==selected||(action==2&&owner(file)==series)){
      if(file.find('/')!=string::npos||file.find('\\')!=string::npos||remove((paths::GetBookDir()+"/"+file).c_str())!=0)++failed;
      else raw.erase(remove(raw.begin(),raw.end(),file),raw.end());
     }if(!save("history",raw))notice("Error al actualizar historial.");
     hist=history12(alternates,locals);files=local();if(failed)notice("Algunos archivos no se pudieron eliminar.");
    }}dirty=true;break;
   }
   bool grid=historyTab&&(k&KEY_Y);bool open=grid||(k&KEY_A),search=k&KEY_X,browseManhwa=tab==1&&(k&KEY_Y);
   int dx=!!(r&KEY_RIGHT)-!!(r&KEY_LEFT),dy=!!(r&KEY_DOWN)-!!(r&KEY_UP);
   if(tab==0&&dy){shelf=max(0,min((int)rows.size()-1,shelf+dy));p=0;dirty=true;break;}
   if(dx||dy){p+=dx+dy*(tab==1?4:1);dirty=true;break;}
   if(k&KEY_TOUCH){
    touchPosition t;hidTouchRead(&t);int x=t.px,y=t.py,n=-1;
    if(y<29){tab=min(4,max(0,(x-12)/59));dirty=true;break;}
    if(tab==0&&v[p]=="Buscar manga")search=true;
    else if(tab==1&&y<70){if(x>=220)browseManhwa=true;else search=true;}
    else if(tab==1&&y>=72&&x>=17&&x<300&&(x-17)%76<55&&(y-72)%85<77)n=first+(y-72)/85*4+(x-17)/76;
    else if(tab==0&&x>=16&&x<302&&(x-16)%76<58){
     int yy=y-50;
     if(yy>=0&&yy%103<80){int row=rowStart+yy/103;
      if(row<(int)rows.size()){n=(row==shelf?first:0)+(x-16)/76;
       if(row!=shelf&&n<(int)rows[row].size()){shelf=row;p=n;dirty=true;break;}}}
    }else if(tab==4&&y>=36&&y<226)n=first+(y-36)/38;
    else if(tab>=2&&y>=38&&y<230)n=first+(y-38)/64;
    if(n>=0&&n<(int)v.size()){if(n==p)open=true;else{p=n;dirty=true;break;}}
   }
   if(browseManhwa){
    prediction17.reset();loader.clear();string html;
    display("Manhwa",{},0,"B  Cancelar","MangaKatana");
    if(net.get(K+"/genre/manhwa",html)){
     discover(html,K);auto found=links(html,K);
     if(!found.empty()){results=move(found);query="Manhwa";cursor[1]=0;}
     else notice("No manhwa found.");
    }else if(!cancel)notice(err);
    dirty=true;break;
   }
   if(search||(open&&((tab==1&&v.empty())||(tab==0&&v[p]=="Buscar manga")))){
    prediction17.reset();loader.clear();string q=keyinput();dirty=true;if(q.empty())break;
    query=q;results=net.search(q,mode==1?K:P);
    if(!mode&&!cancel&&!stop){auto more=net.search(q,K);results.insert(results.end(),more.begin(),more.end());}
    if(results.empty()&&!cancel)notice(err);
    tab=1;cursor[1]=0;break;
   }
   if(open&&!v.empty()){
    if(!grid&&tab!=4)audit19::begin(grid?"grid":tab==3?"local":historyTab?(locals.count(v[p])?"history_local":"history"):"menu");
    dirty=true;loader.clear();if(grid)gridCancel18();
    if(tab==4){
     if(p==5){lionden_back();return "";}
     if(p==4){chooseLanguage(false);break;}
     if(p==2){prediction17.reset();diagnostics23(net);break;}
     if(p==3){audit19::flushAll();audit19::toggle23();break;}
     if(p==0){mode=(mode+1)%3;if(!save("source",{to_string(mode)}))notice("Error de escritura");}
     else if(saved.empty())notice("Pulsa X en Capitulos para guardar una serie.");
     else{tab=0;shelf=hist.empty()?0:1;cursor[0]=0;}
     break;
    }
    string u=v[p];
    if(historyTab&&!grid&&locals.count(u)&&exists(locals[u])){trimArt(8);return locals[u];}
    if(historyTab&&!grid){
     auto mark=load("resume"+idof(u));
     if(validDirect(u,mark)){
      session.parent=u;session.chapters={mark[2]};session.pos=0;
      session.single=session.direct=true;break;
     }
    }
    if(!starts(u,"https://")){if(exists(u)){trimArt(8);return u;}notice("Falta el archivo en la SD.");break;}
    string html;display("Capitulos",{},0,"B  Cancelar",nameOf(u));
    string alternate;
    if((tab==2 || (tab==0 && !hist.empty() && shelf==0)) && alternates.count(u))
      alternate=alternates.at(u);
    auto chapters=fetchSeries(net,u,html,alternate);
    if(chapters.empty()){notice(err);break;}
    synopsis[u]=meta(html,"og:description");if(synopsis[u].empty())synopsis[u]=meta(html,"description");
    if(!images.count(u)){string img=extractCoverUrl(html,base(u));if(starts(img,"https://"))images[u]=img;}
    cacheRead(u); // Never delay opening chapters for a cover.
    session.parent=u;session.chapters=move(chapters);int match=match12(u,session.chapters,load("resume"+idof(u)));
    session.pos=max(0,match);session.single=false;session.direct=historyTab&&!grid&&match>=0;
    break;
   }
   if(tab==3){
    for(int q=first;q<min(first+3,(int)v.size());q++)if(repaired.insert(v[q]).second){if(recoverLocalCover(v[q])){dirty=true;refresh=true;}break;}
    if(refresh)break;
   }
   // On a settled results screen let one idle lane warm the following
   // row. No extra detail requests, and never displace a visible cover.
   bool extra=false;
   if(tab==1&&warm<min(first+12,(int)v.size())&&osGetTime()-idleSince>=350 &&
      !loader.a.h&&!loader.a.queued&&!loader.a.decoding &&
      !loader.b.h&&!loader.b.queued&&!loader.b.decoding &&
      !loader.c.h&&!loader.c.queued&&!loader.c.decoding &&
      all_of(visible.begin(),visible.end(),[](const string&u){return !artFor(u).empty();})){
    const string &key=v[warm++];
    if(images.count(key)){
     cacheRead(key);
     if(artFor(key).empty()){visible.push_back(key);extra=true;}
    }
   }
   if(!pred.key.empty()&&!pred.tried&&osGetTime()-pred.since>=220){
    pred.tried=true;
    auto mark=load("resume"+idof(pred.key));
    if(validDirect(pred.key,mark)&&!exists(mark[1])){
     pred.chapter=mark[2];
     auto progress=readProgress("Online - "+mark[1]);
     pred.page=progress.page;pred.total=progress.count;
     const bool haveSession=session.lastChapter==pred.chapter&&!session.lastPages.empty()&&osGetTime()-session.fetchedAt<90000;
     if(pred.recover(mark[2],progress.page,progress.count)){ /* exact image ready */ }
     else if(!haveSession){
      pred.job.start(pred.chapter);
      audit19::prediction("history_start",pred.page,audit19::urlId(pred.chapter),progress.page>=0?"saved_page":"no_saved_page",-1,-1,0,0,("pages="+to_string(progress.count)).c_str());
     }else{
      pred.seed(pred.chapter,session.lastPages,session.fetchedAt);
      audit19::prediction("history_seed",pred.page,audit19::urlId(pred.chapter),"index_ram",-1,-1,0,0,("pages="+to_string(session.lastPages.size())).c_str());
     }
    }
   }
   if(pred.job.handle)pred.pump();
   bool changed=!pred.job.handle&&loader.tick(net,tab==0&&mode!=1,tab==0&&mode!=2);
   if(extra)visible.pop_back();
   if(changed){dirty=true;refresh=true;break;}
  }
  if(refresh)dirty=true;
 }
 return "";
}
