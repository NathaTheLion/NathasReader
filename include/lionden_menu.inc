#include "lionden_navigation.h"
#include "app/version.h"

int LionDenMenu(bool video, int previous_mode=-1) {
 using namespace m3;
 Canvas(GFX_BOTTOM).rect(0,0,320,240,bg);
 const bool returning=previous_mode>=0;
 if(!returning)boot();
 int selected=lionden::ModeAvailable(previous_mode,video)?previous_mode:lionden::kManga;
 // A / B / START or a touch that dismissed the previous screen must not
 // accidentally open or close the chooser. Paint it while waiting for release.
 bool release_pending=returning;
 // Draw both buffers before leaving the display idle.
 int dirty=2;
 while(aptMainLoop()){
  if(dirty){
   bootFrame(36);
   Canvas top(GFX_TOP),bot(GFX_BOTTOM);
   const string hint=selected==1?"Watch anime":selected==2?"Read novels and books":"Read manga and manhwa";
   top.label((400-Canvas::width(hint))/2,192,hint,white);
   if(!envIsHomebrew()){
    const string back="B on Home / START returns to Lion's Den";
    top.label((400-Canvas::width(back))/2,215,back,muted);
   }
   bot.rect(0,0,320,240,bg);
   for(int i=0;i<3;++i){
    const int x=8+i*104;
    const bool active=selected==i;
    const int fg=active?bg:(i==1&&!video?muted:white);
    bot.rect(x,40,96,148,active?red:panel);
    const int cx=x+48;
    if(i==1){
     for(int j=0;j<34;++j)bot.rect(cx-12,76+j,2+min(j,33-j)*3/2,1,fg);
    }else if(i==2){
     bot.rect(cx-17,75,31,34,fg);
     bot.rect(cx-13,78,24,27,active?red:panel);
     bot.rect(cx-10,85,18,2,fg);
     bot.rect(cx-10,92,14,2,fg);
     bot.rect(cx-17,109,31,3,fg);
    }else{
     for(int j=0;j<20;++j){
      bot.rect(cx-21+j,76+j/4,1,30,fg);
      bot.rect(cx+20-j,76+j/4,1,30,fg);
     }
    }
    const string label=i==1?"Anime":i==2?"Novels":"Manga";
    bot.type(cx-Canvas::width(label,ink::large)/2,130,label,fg,ink::large);
   }
   if(!envIsHomebrew()){
    bot.rect(8,192,304,23,panel);
    const string update="SELECT  Updates  |  v" VERSION;
    bot.label((320-Canvas::width(update))/2,204,update,red);
   }
   const string help=video?"A  Open      B / START  Exit":"Anime requires New 3DS or New 2DS XL";
   bot.label((320-Canvas::width(help))/2,229,help,muted);
   gfxFlushBuffers();gfxSwapBuffers();--dirty;
  }
  gspWaitForVBlank();hidScanInput();
  const u32 keys=hidKeysDown();
  if(release_pending){
   if(!(hidKeysHeld()&(KEY_A|KEY_B|KEY_START|KEY_TOUCH|KEY_SELECT)))release_pending=false;
   continue;
  }
  if(keys&(KEY_B|KEY_START))return -1;
  if(!envIsHomebrew()&&(keys&KEY_SELECT))return lionden::kUpdates;
  if(keys&KEY_TOUCH){
   touchPosition t;hidTouchRead(&t);
   if(!envIsHomebrew()&&t.px>=8&&t.px<312&&t.py>=192&&t.py<215)return lionden::kUpdates;
   if(t.py>=40&&t.py<188){
    if(t.px>=8&&t.px<104)return 0;
    if(video&&t.px>=112&&t.px<208)return 1;
    if(t.px>=216&&t.px<312)return 2;
   }
  }
  if(keys&KEY_A)return selected;
  if(keys&(KEY_LEFT|KEY_RIGHT|KEY_L|KEY_R)){selected=lionden::NextMode(selected,(keys&(KEY_RIGHT|KEY_R))?1:-1,video);dirty=2;}
 }
 return -1;
}
