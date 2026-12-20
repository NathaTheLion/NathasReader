#pragma once
#include "manga_policy.h"
#include "stb_image.h"
#include <cstring>
#include <memory>
#ifdef M3_COVER_CODECS
#include <src/webp/decode.h>
#include <avif/avif.h>
#endif
namespace m3 {
using Pixels=std::vector<unsigned char>;
inline bool thumbnail(const unsigned char *p,int w,int h,Pixels &out) {
 if(!p||!policy::ValidCoverSource(w,h))return false;
 const int tw=policy::kThumbWidth,th=policy::kThumbHeight;
 out.resize(policy::kThumbBytes);
 for(int y=0;y<th;++y){
  const int a=y*h/th,b=std::max(a+1,(y+1)*h/th);
  for(int x=0;x<tw;++x){
   const int l=x*w/tw,r=std::max(l+1,(x+1)*w/tw);
   unsigned sums[3]={};
   for(int j=a;j<b;++j)for(int i=l;i<r;++i)
    for(int c=0;c<3;++c)sums[c]+=p[(j*w+i)*3+c];
   for(int c=0;c<3;++c)out[(y*tw+x)*3+c]=sums[c]/((r-l)*(b-a));
  }
 }
 return true;
}
inline bool makeThumbnail(const std::string &bytes, Pixels &out){
 out.clear();
 if(bytes.size()<12||bytes.size()>policy::kMaxCoverBytes)return false;
 const auto *d=reinterpret_cast<const unsigned char*>(bytes.data());
 int w=0,h=0,n=0;
#ifdef M3_COVER_CODECS
 if(!memcmp(d,"RIFF",4)&&!memcmp(d+8,"WEBP",4)){
  if(!WebPGetInfo(d,bytes.size(),&w,&h)||!policy::ValidCoverSource(w,h))return false;
  WebPDecoderConfig cfg;
  if(!WebPInitDecoderConfig(&cfg))return false;
  cfg.options.use_scaling=1;
  cfg.options.scaled_width=policy::kThumbWidth;
  cfg.options.scaled_height=policy::kThumbHeight;
  cfg.output.colorspace=MODE_RGB;
  out.resize(policy::kThumbBytes);
  cfg.output.is_external_memory=1;
  cfg.output.u.RGBA.rgba=out.data();
  cfg.output.u.RGBA.stride=3*policy::kThumbWidth;
  cfg.output.u.RGBA.size=out.size();
  bool ok=WebPDecode(d,bytes.size(),&cfg)==VP8_STATUS_OK;
  WebPFreeDecBuffer(&cfg.output);
  if(!ok)out.clear();
  return ok;
 }
 if(!memcmp(d+4,"ftyp",4)){
  std::unique_ptr<avifDecoder,decltype(&avifDecoderDestroy)> dec(avifDecoderCreate(),avifDecoderDestroy);
  if(!dec)return false;
  dec->maxThreads=1;dec->ignoreExif=AVIF_TRUE;dec->ignoreXMP=AVIF_TRUE;
  dec->imageDimensionLimit=policy::kCoverMaxHeight;
  dec->imageSizeLimit=policy::kCoverMaxPixels;dec->imageCountLimit=1;
  if(avifDecoderSetIOMemory(dec.get(),d,bytes.size())!=AVIF_RESULT_OK ||
     avifDecoderParse(dec.get())!=AVIF_RESULT_OK ||
     !policy::ValidCoverSource(dec->image->width,dec->image->height)||
     dec->image->depth!=8 || avifDecoderNextImage(dec.get())!=AVIF_RESULT_OK)return false;
  avifRGBImage rgb;
  avifRGBImageSetDefaults(&rgb,dec->image);
  rgb.format=AVIF_RGB_FORMAT_RGB;rgb.depth=8;rgb.maxThreads=1;
  if(!policy::ValidCoverSource(rgb.width,rgb.height)||avifRGBImageAllocatePixels(&rgb)!=AVIF_RESULT_OK)return false;
  bool ok=avifImageYUVToRGB(dec->image,&rgb)==AVIF_RESULT_OK &&
          rgb.rowBytes==rgb.width*3 && thumbnail(rgb.pixels,rgb.width,rgb.height,out);
  avifRGBImageFreePixels(&rgb);
  return ok;
 }
#endif
 if(!stbi_info_from_memory(d,bytes.size(),&w,&h,&n)||!policy::ValidCoverSource(w,h))return false;
 auto p=stbi_load_from_memory(d,bytes.size(),&w,&h,&n,3);
 bool ok=thumbnail(p,w,h,out);
 stbi_image_free(p);
 return ok;
}
}
