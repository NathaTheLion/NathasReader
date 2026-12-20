#pragma once
#include <3ds.h>
#include <cstdio>
namespace open18 {
struct Trace { u64 start=0,id=0; const char *origin="none"; };
inline Trace &trace(){static Trace t;return t;}
inline void begin(const char *origin){auto &t=trace();t.start=osGetTime();++t.id;t.origin=origin;}
inline void event(const char *stage,int page=-1){auto &t=trace();if(!t.start)return;FILE *f=fopen("sdmc:/audit18.log","a");if(f){fprintf(f,"opening id=%llu origin=%s stage=%s page=%d elapsed_ms=%llu\n",(unsigned long long)t.id,t.origin,stage,page,(unsigned long long)(osGetTime()-t.start));fclose(f);}}
inline void finish(int page){event("draw",page);trace().start=0;}
inline void cancel(){trace().start=0;}
}
