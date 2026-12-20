#pragma once
#include <string>
#include <cstdint>
using u8=uint8_t;using u32=uint32_t;using gfxScreen_t=int;
enum{GFX_TOP,GFX_BOTTOM,GFX_LEFT,SWKBD_TYPE_NORMAL,SWKBD_NOTEMPTY_NOTBLANK,SWKBD_BUTTON_CONFIRM};
enum{KEY_START=1,KEY_B=2,KEY_A=4,KEY_DOWN=8,KEY_UP=16,KEY_RIGHT=32,KEY_LEFT=64,KEY_TOUCH=128,KEY_R=256,KEY_L=512,KEY_X=1024};
struct touchPosition {int px=0,py=0;};struct SwkbdState{};
u8 topBuf[400*240*3],bottomBuf[320*240*3];
u8* gfxGetFramebuffer(int s,int,void*,void*){return s==GFX_TOP?topBuf:bottomBuf;}
void hidScanInput(){}void gfxFlushBuffers(){}void gfxSwapBuffers(){}void gspWaitForVBlank(){}
bool aptMainLoop(){return true;}int hidKeysDown(){return KEY_B;}int hidKeysDownRepeat(){return 0;}
void hidTouchRead(touchPosition*){}void hidSetRepeatParameters(int,int){}
void swkbdInit(...){}void swkbdSetHintText(...){}void swkbdSetValidation(...){}int swkbdInputText(...){return 0;}
int socInit(...){return -1;}bool R_FAILED(int r){return r<0;}void socExit(){}
using u64=uint64_t;using u16=uint16_t;enum{KEY_Y=2048};inline u64 osGetTime(){return 10000;}
inline unsigned char osGetWifiStrength(){return 2;}
using LightEvent=int;using Thread=void*;using s32=int;using Result=int;
enum{RESET_STICKY,CUR_THREAD_HANDLE};
inline void LightEvent_Init(...){}inline void LightEvent_Clear(...){}inline void LightEvent_Wait(...){}inline void LightEvent_Signal(...){}
inline int svcGetThreadPriority(...){return 0;}inline Thread threadCreate(...){return nullptr;}
static int joinCode=0,freeCount=0;
inline void svcSleepThread(long long){}
inline Result threadJoin(...){return joinCode;}inline void threadFree(...){++freeCount;}inline bool R_SUCCEEDED(int x){return x>=0;}
