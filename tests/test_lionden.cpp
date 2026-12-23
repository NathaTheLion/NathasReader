#include <cassert>
#include <string>
#include <algorithm>
#include <initializer_list>
#include <vector>
#include "lionden_navigation.h"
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
bool aptMainLoop(){return !keys.empty();}
bool envIsHomebrew(){return false;}
void gfxFlushBuffers(){}
void gfxSwapBuffers(){}
void gspWaitForVBlank(){}
void hidScanInput(){}
unsigned hidKeysDown(){auto k=keys.front();keys.erase(keys.begin());return k;}
void hidTouchRead(touchPosition *t){*t=tap;}
#include "lionden_menu.inc"
int main(){
 using namespace lionden;
 assert(RelaunchMode(MakeRelaunchIntent(0),true,false)==0);
 assert(RelaunchMode(MakeRelaunchIntent(1),true,true)==1);
 assert(RelaunchMode(MakeRelaunchIntent(1),true,false)==-1);
 assert(RelaunchMode(MakeRelaunchIntent(0),false,true)==-1);
 assert(RelaunchMode(MakeRelaunchIntent(2),true,true)==-1);
 assert(RelaunchMode({0,1,0},true,true)==-1);
 assert(RelaunchMode({kRelaunchMagic,2,0},true,true)==-1);
 keys={KEY_A};assert(LionDenMenu(true)==0);
 keys={KEY_RIGHT,KEY_A};assert(LionDenMenu(true)==1);
 keys={KEY_LEFT,KEY_A};assert(LionDenMenu(false)==0);
 tap={220,100};keys={KEY_TOUCH};assert(LionDenMenu(true)==1);
 keys={KEY_TOUCH,KEY_START};assert(LionDenMenu(false)==-1);
 tap={80,100};keys={KEY_TOUCH};assert(LionDenMenu(false)==0);
 keys={KEY_B};assert(LionDenMenu(true)==-1);
}
