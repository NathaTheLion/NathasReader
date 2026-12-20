#pragma once
#include <stdint.h>
inline uint64_t osGetTime(){return 0;}
using u32=uint32_t; using LightLock=int;
inline void LightLock_Init(LightLock*){} inline void LightLock_Lock(LightLock*){} inline void LightLock_Unlock(LightLock*){}
inline int socInit(u32*,u32){return 0;} inline void socExit(){} 
#define R_FAILED(x) ((x)<0)
