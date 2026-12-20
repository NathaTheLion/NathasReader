#pragma once
#include "../audit09/3ds.h"
#include <atomic>
#include <thread>
#include <condition_variable>
#include <mutex>
struct EventTest {std::mutex mutex;std::condition_variable cv;bool ready=false;};
#define LightEvent EventTest
inline void LightEvent_Init(EventTest*,int){}
inline void LightEvent_Wait(EventTest *e){std::unique_lock<std::mutex> l(e->mutex);e->cv.wait(l,[&]{return e->ready;});}
inline void LightEvent_Clear(EventTest *e){std::lock_guard<std::mutex>l(e->mutex);e->ready=false;}
inline void LightEvent_Signal(EventTest *e){std::lock_guard<std::mutex>l(e->mutex);e->ready=true;e->cv.notify_one();}
inline Thread threadCreate(void(*f)(void*),void*p,unsigned,int,int,bool){return new std::thread(f,p);}
inline int threadJoin(Thread t,uint64_t){static_cast<std::thread*>(t)->join();return 0;}
inline void threadFree(Thread t){delete static_cast<std::thread*>(t);freeCount++;}
