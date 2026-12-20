#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "../../source/manga.cpp"
#include <cassert>
#include <fstream>
using namespace m3;
struct Mock{
 int calls=0;
 int failure=0;
 bool get(string url,string&dest,string ref=""){
  ++calls;
  if(ref.empty()){dest="<img class='js-page' data-src='https://test/1'><img class='js-page' data-src='https://test/2'>";return true;}
  if(failure&&last(url)=="2"){if(failure==2)cancel=true;return false;}
  std::ifstream in("page.png",std::ios::binary);dest.assign(std::istreambuf_iterator<char>(in),{});return true;
 }
};
int main(){
 assert(links("<a href='/manga/1/test'><a href='/manga/1/test'>",P).size()==1);
 assert(links("<a href='/manga/abc.1/c2'><a href='/manga/abc.1/c1'>",K,K+"/manga/abc.1")[0]==K+"/manga/abc.1/c1");
 assert(pages("var thzq=['https://test/a.jpg','https://test/b.jpg'];",K).size()==2);
 assert(pages("<img src='https://test/advert.jpg'>",P).empty());
 Mock net;string chapter=P+"/chapters/10-1/abc-chapter-1";
 string file="trial.cbz";remove("book/trial.cbz");
 for(int i:{1,2}){net.failure=i;assert(!download(net,chapter,file));assert(!exists(file));assert(access("download.part",F_OK)!=0);cancel=false;}
 net.failure=0;assert(download(net,chapter,file));int n=net.calls;assert(download(net,chapter,file)&&n==net.calls);
 recent(file);recent("other.cbz");recent(file);assert(load("history").at(0)==file);
 assert(save("saved",{K+"/manga/abc.1"}));assert(load("saved").size()==1);
 display("Inicio",{"Buscar","Continuar","Guardados","Historial","Descargas","Fuente   /   Auto","Salir"},0,"START  Salir    /    comadreja","Busca una serie para empezar.");
 string u=P+"/manga/1/test"; discover("<a href=\"/manga/1/test\"><img data-src=\"https://test/page.jpg\"></a>",P);assert(images.at(u)=="https://test/page.jpg");
 std::ifstream in("page.png",std::ios::binary);string bytes((std::istreambuf_iterator<char>(in)),{});assert(decodeCover(u,bytes));art.clear();cacheRead(u);assert(art[u].size()==35880);
 int pos=29;List cs;for(int i=1;i<=100;i++)cs.push_back(P+"/chapters/1/test-chapter-"+to_string(i));Network client;assert(chapterView(u,cs,pos,client)==-1);
 results=List(8,u);for(int i=0;i<5;i++){tab=i;assert(menu().empty());}
 puts("PASS parsers / cache / interruption / cancel / history / saved / menu");
}
