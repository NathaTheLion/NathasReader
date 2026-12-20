#include "../../source/manga.cpp"
#include <cassert>
using namespace m3;
void saveFrame(const char *file, int screen){
 Canvas c(screen); FILE*f=fopen(file,"wb");assert(f);
 fprintf(f,"P6\n%d 240\n255\n",c.w);
 for(int y=0;y<240;y++)for(int x=0;x<c.w;x++){
  auto p=c.p+3*(x*240+239-y);fputc(p[2],f);fputc(p[1],f);fputc(p[0],f);
 }
 fclose(f);
}
int main(){
 for(int i=0;i<=36;i+=2){
  char name[32];snprintf(name,sizeof(name),"boot%02d.ppm",i);
  bootFrame(i);saveFrame(name,GFX_TOP);
 }
 auto u=P+"/manga/1/the-last-library";
 synopsis[u]="En una ciudad sin recuerdos, una joven descubre un libro que guarda las historias de sus habitantes.";
 feed={u,P+"/manga/2/sol",P+"/manga/3/pulso",P+"/manga/4/oceano"};
 feedK={K+"/manga/horizonte.1",K+"/manga/la-casa.2",K+"/manga/eco.3",K+"/manga/sombra.4"};
 for(int i=0;i<8;i++){
  Pixels pix(policy::kThumbBytes);
  for(int y=0;y<130;++y)for(int x=0;x<92;++x){
   int a=3*(y*92+x),dx=x-46,dy=y-52;
   int color=dx*dx+dy*dy<33*33?0xffdda3:0x241531;
   if(y>82-abs(x-50)/2)color=0xbc263f;
   if(y>83+x/3)color=0x21162c;
   if(y>116-x/2)color=0x120e18;
   if(i==1)color=abs((x+y*2)%42-21)<5?0xff7350:(dx*dx+dy*dy<22*22?0x101514:0x254942);
   if(i==2)color=(x/9+y/12)%2?0x462e74:0x1e2049;
   if(i==2 && abs(dx*dx+dy*dy-680)<115)color=0xffece6;
   if(i==3)color=abs(dx)+abs(dy)<29?0xffaa52:(y%13<3?0x3e6278:0x0d293e);
   if(i>3)color=(x*(i-2)+y*2)%61<25?0x241a2e:0xd43a51;
   if(i>3 && (dx*dx+dy*dy<34*34))color=(dx*dx+dy*dy<31*31)?0x161927:0xffeed9;
   for(int c=0;c<3;c++)pix[a+(c+i)%3]=color>>(16-8*c);
  }
  if(i<4)art[feed[i]]=pix;else art[feedK[i-4]]=pix;
 }
 menu();saveFrame("top.ppm",GFX_TOP);saveFrame("bottom.ppm",GFX_BOTTOM);
}
namespace manga_online {
const char *Folder(){return "manga-online:";}
bool InitNetwork(){return false;}
bool Prime15(const std::string&,const std::string&,const std::string&){return false;}
void Prepare(const std::string&,const std::string&,const std::vector<std::string>&){}
}
bool IndexCbzArchiveEntries(const std::string &,std::vector<CbzPageEntry>*){return false;}
bool ReadCbzArchiveEntryBytes(const std::string &,const CbzPageEntry &,std::vector<unsigned char> *,size_t){return false;}
bool DecodeCbzPageImage(const std::vector<unsigned char>&,int,int,int,CbzDecodedPage*){return false;}
bool ScaleCbzBitmap(const CbzBitmap&,int,int,bool,CbzBitmap*){return false;}
