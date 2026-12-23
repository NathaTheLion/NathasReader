int LionDenMenu(bool video, int previous_mode=-1) {
 using namespace m3;
 Canvas(GFX_BOTTOM).rect(0,0,320,240,bg);
 const bool returning=previous_mode>=0;
 if(!returning)boot();
 int selected=video&&previous_mode==1?1:0;
 // A / B / START or a touch that dismissed the previous screen must not
 // accidentally open or close the chooser. Paint it while waiting for release.
 bool release_pending=returning;
 // Draw both buffers before leaving the display idle.
 int dirty=2;
 while(aptMainLoop()){
  if(dirty){
   bootFrame(36);
   Canvas top(GFX_TOP),bot(GFX_BOTTOM);
   const string hint=selected?"Watch anime":"Read manga";
   top.label((400-Canvas::width(hint))/2,192,hint,white);
   if(!envIsHomebrew()){
    const string back="B on Home / START returns to Lion's Den";
    top.label((400-Canvas::width(back))/2,215,back,muted);
   }
   bot.rect(0,0,320,240,bg);
   for(int i=0;i<2;++i){
    const int x=12+i*152;
    const bool active=selected==i;
    const int fg=active?bg:(i&&!video?muted:white);
    bot.rect(x,40,144,148,active?red:panel);
    const int cx=x+72;
    if(i){
     for(int j=0;j<34;++j)bot.rect(cx-12,76+j,2+min(j,33-j)*3/2,1,fg);
    }else{
     for(int j=0;j<20;++j){
      bot.rect(cx-21+j,76+j/4,1,30,fg);
      bot.rect(cx+20-j,76+j/4,1,30,fg);
     }
    }
    const string label=i?"Anime":"Manga";
    bot.type(cx-Canvas::width(label,ink::large)/2,130,label,fg,ink::large);
   }
   const string help=video?"A  Open      START  Exit":"Anime requires New 3DS or New 2DS XL";
   bot.label((320-Canvas::width(help))/2,211,help,muted);
   gfxFlushBuffers();gfxSwapBuffers();--dirty;
  }
  gspWaitForVBlank();hidScanInput();
  const u32 keys=hidKeysDown();
  if(release_pending){
   if(!(hidKeysHeld()&(KEY_A|KEY_B|KEY_START|KEY_TOUCH)))release_pending=false;
   continue;
  }
  if(keys&(KEY_B|KEY_START))return -1;
  if(keys&KEY_TOUCH){
   touchPosition t;hidTouchRead(&t);
   if(t.py>=40&&t.py<188){
    if(t.px>=12&&t.px<156)return 0;
    if(video&&t.px>=164&&t.px<308)return 1;
   }
  }
  if(keys&KEY_A)return selected;
  if(video&&(keys&(KEY_LEFT|KEY_RIGHT|KEY_L|KEY_R))){selected^=1;dirty=2;}
 }
 return -1;
}
