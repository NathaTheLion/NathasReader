#include <cassert>
#include <string>
#include <algorithm>
#include <initializer_list>
#include <vector>
#include <limits>
#include "lionden_navigation.h"
#include "lionden_panel_math.h"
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
enum {GFX_TOP,GFX_BOTTOM,KEY_B=2,KEY_START=4,KEY_TOUCH=8,KEY_A=16,KEY_LEFT=32,KEY_RIGHT=64,KEY_L=128,KEY_R=256};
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
 assert(RelaunchMode(MakeRelaunchIntent(0),true,false)==0);
 assert(RelaunchMode(MakeRelaunchIntent(1),true,true)==1);
 assert(RelaunchMode(MakeRelaunchIntent(1),true,false)==-1);
 assert(RelaunchMode(MakeRelaunchIntent(0),false,true)==-1);
 assert(RelaunchMode(MakeRelaunchIntent(2),true,true)==2);
 assert(RelaunchMode(MakeRelaunchIntent(2),true,false)==2);
 assert(RelaunchMode(MakeRelaunchIntent(3),true,true)==-1);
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
