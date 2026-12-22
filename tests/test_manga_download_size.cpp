#include "manga_download_size.h"
#include "formats/cbz/cbz_preload_policy.h"
#include <cassert>
#include <iostream>

int main(){
  using namespace manga_download_size;
  assert(SampleIndices(0,3).empty());
  assert(SampleIndices(1,3)==std::vector<size_t>{0});
  assert((SampleIndices(3,10)==std::vector<size_t>{0,1,2}));
  assert((SampleIndices(101,3)==std::vector<size_t>{0,50,100}));
  assert(SampleIndices(4000,3).size()==3);
  Estimate sizes;
  sizes.Add(0);
  assert(sizes.measured==0 && ChapterBytes(sizes,100)==0);
  sizes.Add(1024);sizes.Add(3072);
  assert(sizes.measured==2 && sizes.For(100)==204800);
  assert(ChapterBytes(sizes,100)==204800+12800+22);
  Estimate series;
  series.Add(5ull*1024*1024);series.Add(15ull*1024*1024);
  assert(series.For(4000)==40000ull*1024*1024);
  assert(Format(1024)=="1 KiB");
  assert(Format(1024*1024)=="1.0 MiB");
  assert(Format(1024ull*1024*1024)=="1.00 GiB");
  using namespace cbz_preload_policy;
  const int fit=pdf_view_utils::kMangaFitZoomIndex;
  assert(CanPreload(false,4,5,false,kOldSpeculativeFree,fit,false));
  assert(CanPreload(false,4,5,false,kOldSpeculativeFree,fit,true));
  assert(!CanPreload(false,4,6,false,kOldSpeculativeFree,fit,false));
  assert(!CanPreload(false,4,5,true,kOldSpeculativeFree,fit,false));
  assert(!CanPreload(false,4,5,false,kOldSpeculativeFree-1,fit,false));
  assert(!CanPreload(false,4,5,false,kOldSpeculativeFree,pdf_view_utils::kMangaMaxZoomIndex,true));
  assert(CanPreload(false,4,4,true,0,pdf_view_utils::kMangaMaxZoomIndex,true));
  assert(CanPreload(true,4,8,false,0,pdf_view_utils::kMangaMaxZoomIndex,true));
  std::cout << "Download estimate tests passed\n";
}
