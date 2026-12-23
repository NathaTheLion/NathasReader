#include <cassert>
#include <string>
#include <algorithm>
#include <initializer_list>
#include <vector>
#include <limits>
#include "lionden_panel_math.h"
#include "reader/reader_controls.h"
#include "shared/text_screen_geometry.h"
struct TestNovelKeys {
 unsigned a=1u<<0,b=1u<<1,x=1u<<2,y=1u<<3,l=1u<<4,r=1u<<5,zl=1u<<6,zr=1u<<7;
 unsigned dup=1u<<8,ddown=1u<<9,dleft=1u<<10,dright=1u<<11;
 unsigned up=1u<<12,down=1u<<13,left=1u<<14,right=1u<<15,start=1u<<16,select=1u<<17;
};
namespace m3 {
using namespace std;
namespace ink {const int large=1;}
struct Canvas {
 Canvas(int){}
 void rect(int,int,int,int,int){}
 void label(int,int,string,int){}
 void type(int,int,string,int,int){}
 static int width(string s,int=0){return int(s.size());}
};
const int bg=0,muted=1,white=2,red=3,panel=4;
void boot(){}
void bootFrame(int){}
}
using u32=unsigned;
enum {GFX_TOP,GFX_BOTTOM,KEY_B=2,KEY_START=4,KEY_TOUCH=8,KEY_A=16,KEY_LEFT=32,KEY_RIGHT=64,KEY_L=128,KEY_R=256,KEY_SELECT=512};
struct touchPosition {int px,py;};
touchPosition tap;
std::vector<unsigned> keys;
unsigned held=0;
bool aptMainLoop(){return !keys.empty();}
bool envIsHomebrew(){return false;}
void gfxFlushBuffers(){}
void gfxSwapBuffers(){}
void gspWaitForVBlank(){}
void hidScanInput(){}
unsigned hidKeysDown(){auto k=keys.front();keys.erase(keys.begin());held=k;return k;}
unsigned hidKeysHeld(){return held;}
void hidTouchRead(touchPosition *t){*t=tap;}
#include "lionden_menu.inc"
int main(){
 using namespace lionden;
 // Single-screen reading is a different pagination layout, while geometry
 // remains native landscape and the older dual-page layout is unchanged.
 using namespace orientation_utils;
 assert(IsLandscape(ORIENT_LANDSCAPE_TOP_ONLY));
 assert(FirstScreenIsLeft(ORIENT_LANDSCAPE_TOP_ONLY));
 assert(EndsPage(ORIENT_LANDSCAPE_TOP_ONLY,0));
 assert(!EndsPage(ORIENT_LANDSCAPE,0)&&EndsPage(ORIENT_LANDSCAPE,1));
 assert(!EndsPage(ORIENT_TURNED_LEFT,0)&&EndsPage(ORIENT_TURNED_LEFT,1));
 auto top=text_screen_geometry::ResolveReadingScreenGeometry(ORIENT_LANDSCAPE_TOP_ONLY,0);
 assert(top.width==400&&top.height==240);
 TestNovelKeys key;
 auto controls=BuildLionDenNovelControls(key);
 assert(controls.page_next==(key.dright|key.right));
 assert(controls.page_prev==(key.dleft|key.left));
 assert(controls.back_to_library==(key.b|key.start));
 assert(!(controls.page_prev&controls.back_to_library));
 assert(controls.zoom_in==key.r&&controls.zoom_out==key.l);
 assert(controls.fixed_page_prev==key.dleft&&controls.fixed_page_next==key.dright);
 assert(RelaunchMode(MakeRelaunchIntent(0),true,false)==0);
 assert(RelaunchMode(MakeRelaunchIntent(1),true,true)==1);
 assert(RelaunchMode(MakeRelaunchIntent(1),true,false)==-1);
 assert(RelaunchMode(MakeRelaunchIntent(0),false,true)==-1);
 assert(RelaunchMode(MakeRelaunchIntent(2),true,true)==2);
 assert(RelaunchMode(MakeRelaunchIntent(2),true,false)==2);
 assert(RelaunchMode(MakeRelaunchIntent(kUpdates),true,true)==kUpdates);
 assert(RelaunchMode(MakeRelaunchIntent(4),true,true)==-1);
 keys={KEY_SELECT};assert(LionDenMenu(true)==kUpdates);
 tap={160,202};keys={KEY_TOUCH};assert(LionDenMenu(true)==kUpdates);
 assert(RelaunchMode({0,1,0},true,true)==-1);
 assert(RelaunchMode({kRelaunchMagic,2,0},true,true)==-1);
 keys={KEY_A};assert(LionDenMenu(true)==0);
 keys={KEY_RIGHT,KEY_A};assert(LionDenMenu(true)==1);
 keys={KEY_LEFT,KEY_A};assert(LionDenMenu(false)==2);
 tap={160,100};keys={KEY_TOUCH};assert(LionDenMenu(true)==1);
 keys={KEY_TOUCH,KEY_START};assert(LionDenMenu(false)==-1);
 tap={250,100};keys={KEY_TOUCH};assert(LionDenMenu(true)==2);
 keys={KEY_TOUCH};assert(LionDenMenu(false)==2);
 keys={KEY_RIGHT,KEY_RIGHT,KEY_A};assert(LionDenMenu(true)==2);
 keys={KEY_RIGHT,KEY_RIGHT,KEY_A};assert(LionDenMenu(false)==0);
 tap={80,100};keys={KEY_TOUCH};assert(LionDenMenu(false)==0);
 keys={KEY_B};assert(LionDenMenu(true)==-1);
 // Returning remembers the previous selection and ignores the exit press
 // until it's released, instead of replaying the splash or opening a mode.
 keys={KEY_A,0,KEY_A};assert(LionDenMenu(true,1)==1);
 keys={KEY_B,KEY_B,0,KEY_RIGHT,KEY_A};assert(LionDenMenu(true,1)==2);
 keys={KEY_TOUCH,0,KEY_A};assert(LionDenMenu(false,1)==0);
 keys={KEY_B,0,KEY_A};assert(LionDenMenu(true,2)==2);
 // The software playback panel must not let metadata draw outside VRAM.
 int x=-4,y=-3,w=20,h=10;
 assert(lionden_clip_panel_rect(&x,&y,&w,&h)&&x==0&&y==0&&w==16&&h==7);
 x=315;y=235;w=20;h=20;
 assert(lionden_clip_panel_rect(&x,&y,&w,&h)&&w==5&&h==5);
 x=INT_MAX;y=0;w=INT_MAX;h=1;
 assert(!lionden_clip_panel_rect(&x,&y,&w,&h));
 assert(lionden_timeline_px(60,120,288)==144);
 assert(lionden_timeline_px(200,120,288)==288);
 assert(lionden_timeline_px(-10,120,288)==0);
 assert(lionden_timeline_px(10,0,288)==0);
 assert(lionden_timeline_px(std::numeric_limits<double>::quiet_NaN(),120,288)==0);
 assert(lionden_timeline_px(10,std::numeric_limits<double>::infinity(),288)==0);
 assert(lionden_display_seconds(123.9)==123);
 assert(lionden_display_seconds(std::numeric_limits<double>::infinity())==0);
}
