#pragma once

#include "book/book.h"

enum class CbzPreloadPumpResult {
  Idle = 0,
  Submitted,
  Integrated,
};

bool RetainOnlineWorker20(Book::CbzState *state);
void InitCbzWorker(Book::CbzState *cbz_state);
void SignalCbzWorkerShutdown(Book::CbzState *cbz_state);
void ShutdownCbzWorker(Book::CbzState *cbz_state);
CbzPreloadPumpResult PumpCbzPreloadWorker(Book::CbzState *cbz_state,
                                          int current_page);

void TraceOpening15(int page,int ready);
void TraceCbzDraw13(int page,bool ready);
