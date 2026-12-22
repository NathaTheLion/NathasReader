// `red` is the inherited accent token; Natha's Reader uses warm gold.
const int bg=0x080808,panel=0x181713,red=0xe0b94f,white=0xfaf8f6,muted=0xbcb7a9;
struct Canvas{
 u8* p;int w,density=1;
 Canvas(gfxScreen_t s):w(s==GFX_TOP?400:320){
  u16 physicalHeight=0;p=gfxGetFramebuffer(s,GFX_LEFT,NULL,&physicalHeight);
  if(s==GFX_TOP&&physicalHeight==800)density=2;
 }
 void pixel(int x,int y,int col,int a=255){
  if(x<0||x>=w||y<0||y>=240||!a)return;
  for(int i=0;i<density;++i){
   u8 *d=p+3*((x*density+i)*240+239-y);int rgb=col;
   for(int k=0;k<3;k++,rgb>>=8)d[k]=((rgb&255)*a+d[k]*(255-a)+127)/255;
  }
 }
 void rect(int x,int y,int width,int height,int col){
  for(int i=max(0,x)*density;i<min(w,x+width)*density;i++)for(int j=max(0,y);j<min(240,y+height);j++){
   u8*d=p+3*(i*240+239-j);d[0]=col;d[1]=col>>8;d[2]=col>>16;
  }
 }
 static int width(const string&s,const ink::Font&f=ink::small){
  int n=0;for(unsigned char c:s)n+=f.advance[(c<32||c>126?'?':c)-32];return n;
 }
 void type(int x,int y,const string&s,int col,const ink::Font&f,int limit=400){
  for(unsigned char c:s){
   int g=(c<32||c>126?'?':c)-32;
   if(x+f.advance[g]>min(limit,w))break;
   auto a=f.alpha+g*f.height*f.stride;
   for(int j=0;j<f.height;j++)for(int i=0;i<f.stride;i++)if(*a++)pixel(x+i,y+j,col,a[-1]);
   x+=f.advance[g];
  }
 }
 void label(int x,int y,const string&s,int col=white,int z=1){
  type(x,y-3,s,col,z==1?ink::small:ink::large);
 }
 void mark(int x,int y,int size,int gap=0){
  for(int j=0;j<size;++j){
   int shift=(size-j)/4;
   for(int k=0;k<3;++k){
    int h=k==1?size*2/3:size;
    if(j<h)rect(x+shift+k*size/3+(k-1)*gap,y+j,max(1,size/4),1,k==1?white:red);
   }
  }
 }
};
static void identity(Canvas &c,int x,int y){
 c.mark(x,y+3,14);c.type(x+22,y,"NATHA'S",white,ink::small);
 c.type(x+26+Canvas::width("NATHA'S"),y,"READER",red,ink::small);
}
static void bootFrame(int frame){
 Canvas t(GFX_TOP);
 t.rect(0,0,400,240,0x050507);
 int q=36-min(frame,36),slide=q*q/10;
 for(int y=0;y<240;y++){
  int x=294-y/3+slide;
  t.rect(x,y,95,1,0x19150a);t.rect(x+101,y,4,1,0x634b18);
 }
 for(int y=0;y<240;y+=5)for(int x=300-y/3+slide;x<390-y/3+slide;x+=5)t.pixel(x,y,0x93742b);
 int word=Canvas::width("NATHA'S READER",ink::logo),start=(400-word)/2;
 t.mark(171,65,48,slide);
 t.type(start-slide,121,"NATHA'S",white,ink::logo);
 t.type(start+Canvas::width("NATHA'S ",ink::logo)+slide,121,"READER",red,ink::logo);
 t.rect(start,170,word,2,0x312a1c);
 t.rect(start,170,word*min(frame,36)/36,2,red);
}
static void boot(){
 for(int i=0;i<=36 && aptMainLoop();i++){
  hidScanInput();if(hidKeysDown())i=36;
  bootFrame(i);gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
 }
 bootFrame(36);gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
}
struct SystemStrip{
 u64 next=0;u8 percent=0;bool charging=false,approx=false,valid=false;int signal=0;
 bool update(){
  u64 now=osGetTime();if(now<next)return false;
  next=now+5000;
#ifdef __3DS__
  signal=min(3,(int)osGetWifiStrength());
  valid=battery_utils::ReadBatteryState(&percent,&charging,&approx);
#else
  signal=2;valid=true;percent=78;
#endif
  return true;
 }
 void draw(Canvas&t){
  update();identity(t,12,5);
  time_t now=time(NULL);char clock[10]={};strftime(clock,sizeof clock,"%H:%M",gmtime(&now));
  t.type(350,5,clock,white,ink::small);
  for(int i=0;i<3;i++)t.rect(252+i*5,18-3*(i+1),3,3*(i+1),i<signal?white:0x45454f);
  string val=valid?(string(charging?"+":"")+(approx?"~":"")+to_string(percent)+"%"):"--";
  t.type(311-Canvas::width(val),5,val,white,ink::small);
  t.rect(317,8,20,10,muted);t.rect(337,11,2,4,muted);t.rect(318,9,18,8,bg);
  if(valid)t.rect(319,10,16*percent/100,6,charging?0x58e6bf:percent<=15?red:white);
 }
};
static SystemStrip strip;
