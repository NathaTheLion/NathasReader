#include "manga_covers.h"
#include <cassert>
#include <fstream>
#include <cstdio>
int main(int argc,char **argv){
 assert(argc>=5);
 for(int i=1;i<argc;i++){
  std::ifstream file(argv[i],std::ios::binary);
  std::string bytes((std::istreambuf_iterator<char>(file)),{});
  m3::Pixels out;
  assert(m3::makeThumbnail(bytes,out));
  assert(out.size()==m3::policy::kThumbBytes);
  assert(out[0]>170 && out[1]<100 && out[2]<100 && out.back()>170);
  for(unsigned n=0;n<32;n++)assert(!m3::makeThumbnail(bytes.substr(0,n),out));
  printf("PASS %s\n",argv[i]);
 }
}
