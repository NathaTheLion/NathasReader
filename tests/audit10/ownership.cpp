#include "../../source/manga.cpp"
#include <cassert>
#include <fstream>
using namespace m3;
int main(int argc,char **argv){
 assert(argc==2);
 std::ifstream in(argv[1],std::ios::binary);
 string jpg((std::istreambuf_iterator<char>(in)),{});
 assert(jpg.size()>12);
 for(int j=0;j<20;j++){
  Decoder12 d;
  for(int i=0;i<500;i++){
   string src=i==0?jpg:"bad";
   assert(d.start(src));
   if(!d.done(false))assert(d.done(true));
   assert(d.decoded.size()==(i==0?policy::kThumbBytes:0));
  }
 }
 assert(freeCount==20);
 puts("PASS 10000 worker publications and 20 joins");
 string u=P+"/manga/1/nana",k=K+"/manga/nana.123",chapter=P+"/chapters/1-2/nana-chapter-2";
 string file=filename(u,chapter);
 List mark={u,file,chapter};
 assert(validDirect(u,mark));assert(!validDirect(k,mark));
 assert(save("resume"+idof(u),mark)&&load("resume"+idof(u))==mark);
 assert(match12(u,{chapter+"0",P+"/chapters/1-2/new-chapter-2",chapter+".5"},mark)==1);
 assert(match12(u,{chapter+"0",chapter+".5"},mark)==-1);
 assert(match12(u,{P+"/chapters/1-3/a-chapter-2",P+"/chapters/1-4/b-chapter-2"},mark)==-1);
 assert(!validDirect(u,{u,file,"https://other.invalid"}));
 assert(!validDirect(u,{u,file,chapter+"/../"}));
 {
  Covers12 pipeline;
  auto &a=pipeline.a;auto &b=pipeline.b;
  a.data=b.data=jpg;a.key=u;b.key=k;
  a.queued=b.queued=true;
  assert(!a.dispatch(false)&&a.decoding);
  assert(!b.dispatch(a.decoding)&&b.queued&&!b.decoding);
  pipeline.c.key="third";pipeline.c.data=jpg;pipeline.c.queued=true;
  assert(!pipeline.c.dispatch(a.decoding)&&pipeline.c.queued&&!pipeline.c.decoding);
  assert(a.finish(true)&&artFor(u).size()==policy::kThumbBytes);
  assert(!b.dispatch(false)&&b.decoding);
  pipeline.writer.pump();
  assert(b.finish(true));
  assert(!pipeline.c.dispatch(false)&&pipeline.c.decoding);
  pipeline.clear();
  assert(access(thumb(u).c_str(),F_OK)==0&&access(thumb(k).c_str(),F_OK)==0);
  assert(artFor("third")==artFor(k));
  assert(artFor(k)==artFor(u)&&artFor(k).size()==policy::kThumbBytes);
  assert(pendingWrites.empty());
  string buf(policy::kMaxCoverBytes,'x');char extra='0';
  assert(!receiveCover(&extra,1,1,&buf));
  art.clear();ages.clear();remove(thumb(u).c_str());
 }
 remember(file,u);assert(save("history",{file,k,u}));
 map<string,string> alt,local;
 string path=paths::GetBookDir()+"/"+file;
 std::ofstream(path).put('x');
 assert(history12(alt,local)==List{u}&&local[u]==file&&alt[u]==k);
 assert(remove(path.c_str())==0);
 assert(history12(alt,local)==List{k}&&local.empty());
 Progress12 p;p.file=file;p.shown(file.c_str(),7,20);p.shown("other",8,20);p.shown(file.c_str(),20,20);
 assert(p.page==7);
 assert(save("page"+idof(file),{file,"7","20"}));
 assert(readProgress(file).page==7);
 for(int i=100;i<148;i++){string key=to_string(i);makeRoomForArt(key);art[key]=Pixels(policy::kThumbBytes,42);}
 cacheRead("100");cacheRead("missing");assert(art.size()==48&&art.count("100")&&!art.count("missing"));
 Pixels pix(policy::kThumbBytes,77);
 assert(writeThumbAtomic(thumb("missing"),pix));
 missing["missing"]=0;cacheRead("missing");
 assert(art.size()==48&&art.count("100")&&!art.count("101")&&art.at("missing")==pix);
 trimArt(8);assert(art.size()==8);
 assert(installCover(u,pix));assert(!pendingWrites.empty());flushOne();
 art.clear();cacheRead(u);assert(art.at(u).size()==policy::kThumbBytes);
 puts("PASS direct, stale and ambiguous bookmarks, local history, progress, LRU and SD");
}
