// Foreground-only health hints. Never change the selected source or SD state.
u64 retry23[2]={};
void health23(const string &b,bool success,u64 now){
 if(b==P||b==K)retry23[b==K]=success?0:now+60000;
}
long budget23(const string &b,u64 now){
 const u64 until=retry23[b==K];
 return until>now&&until-now<=60000&&retry23[b!=K]<=now?1200:4800;
}
string name23(const string &b){return b==K?"MangaKatana":"MangaPill";}
void switching23(const string &b){
 display("Cambiando fuente",{},0,"B  Cancelar",name23(b)+" no disponible. Probando "+name23(b==K?P:K));
}
struct Probe23 {
 string stage="Pendiente";
 long ms=0;
 bool ok=false;
};
template<class Client>
bool probe23(Client &net,const string &b,Probe23 &r,u64 end){
 string body,url;
 r.stage="Busqueda";
 if(cancel||stop||!net.get(b+(b==K?"/page/1?search=vagabond&search_by=m_name":"/search?q=vagabond"),body,"",&url,9L,end))return false;
 if(!url.empty()&&url.back()=='/')url.pop_back();
 if(!series(url,b)){
  auto found=links(body,b);
  if(found.empty())return false;
  url=found.front();
  r.stage="Ficha";
  if(cancel||stop||!net.get(url,body,"",nullptr,9L,end))return false;
 }
 r.stage="Capitulos";
 auto chapters=links(body,b,url);
 if(chapters.empty()||cancel||stop||!net.get(chapters.front(),body,"",nullptr,9L,end))return false;
 r.stage="Imagen";
 auto imgs=pages(move(body),b);
 if(imgs.empty()||cancel||stop||!net.get(imgs.front(),body,chapters.front(),nullptr,9L,end))return false;
 if(body.size()<32||!(starts(body,"\xff\xd8\xff")||starts(body,"\x89PNG\r\n\x1a\n")||
   (starts(body,"RIFF")&&body.substr(8,4)=="WEBP")||starts(body,"GIF8")))return false;
 r.stage="OK";return true;
}
void diagnostics23(Network &net){
 const string before=err;
 while(!stop&&!cancel){
  Probe23 rows[2];
  for(int i=0;i<2;++i){
   const string b=i?P:K;
   display("Comprobar fuentes",{},0,"B  Cancelar",name23(b)+"   /   "+to_string(i+1)+" de 2");
   u64 start=osGetTime();
   rows[i].ok=probe23(net,b,rows[i],start+15000);
   if(stop||cancel)break;
   rows[i].ms=(long)(osGetTime()-start);
   if(rows[i].ok||((rows[i].stage=="Busqueda"||rows[i].stage=="Ficha")&&
      (net.lastResult!=CURLE_OK||net.lastStatus>=500)))health23(b,rows[i].ok,osGetTime());
   audit19::httpf("probe23 provider=%c stage=%s ms=%ld status=%ld curl=%d\n",
     i?'P':'K',rows[i].stage.c_str(),rows[i].ms,net.lastStatus,(int)net.lastResult);
  }
  if(stop||cancel)break;
  Canvas a(GFX_TOP),d(GFX_BOTTOM);
  a.rect(0,0,400,240,bg);d.rect(0,0,320,240,bg);
  a.label(16,18,tr("Estado de fuentes"),white,2);
  for(int i=0;i<2;++i){
   const auto &r=rows[i];int y=60+i*74;
   bool slow=r.ms>=6000;
   int color=!r.ok?red:slow?0xffc247:0x50dd92;
   a.rect(16,y,368,64,panel);a.rect(16,y,4,64,color);
   a.label(30,y+10,name23(i?P:K),white);
   a.label(250,y+10,to_string(r.ms)+" ms",muted);
   a.label(30,y+34,r.ok?tr(slow?"Lenta":"Disponible"):tr("Fallo en ")+tr(r.stage),color);
  }
  a.label(16,216,tr("Prueba desde esta consola"),muted);
  d.label(18,38,tr("Busqueda, ficha, capitulo e imagen"));
  d.label(18,72,tr("Si fallan ambas, revisa el Wi-Fi."),muted);
  d.label(18,190,tr("A  Repetir       B  Volver"),white);
  gfxFlushBuffers();gfxSwapBuffers();
  bool repeat=false;
  while(aptMainLoop()){
   gspWaitForVBlank();hidScanInput();u32 key=hidKeysDown();
   if(key&KEY_B)break;
   if(key&KEY_A){repeat=true;break;}
   if(key&KEY_START){stop=true;break;}
  }
  if(!repeat)break;
 }
 err=before;cancel=false;
}
