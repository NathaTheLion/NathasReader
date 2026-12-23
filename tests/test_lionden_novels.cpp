#include <cassert>
#include "lionden_novels.h"
using namespace lionden_novels;
int main(){
 assert(SeriesId("/example-novel.html")=="example-novel");
 assert(SeriesId("https://www.novelfull.com/sample.html")=="sample");
 assert(SeriesId("https://novelfull.com.evil/sample.html").empty());
 assert(SeriesId("//evil.example/sample.html").empty());
 assert(SeriesId("//www.novelfull.com/sample.html")=="sample");
 assert(SeriesId("/example/another.html").empty());
 assert(SeriesId("/../sample.html").empty());
 assert(ChapterId("/example-novel/chapter-1.html","example-novel")=="chapter-1");
 assert(ChapterId("/other/chapter-1.html","example-novel").empty());
 assert(ChapterId("/example-novel/chapter-1/extra.html","example-novel").empty());
 assert(SeriesUrl("example-novel",2)=="https://novelfull.com/example-novel.html?page=2");
 assert(ChapterUrl("example-novel","chapter-1")=="https://novelfull.com/example-novel/chapter-1.html");
 assert(ChapterUrl("..","chapter-1").empty());
 assert(CacheFile("test","chapter-1")!=CacheFile("test","chapter-2"));
 assert(CacheFile("test","chapter-1")!=CacheFile("other","chapter-1"));
 const string results=R"(
 <!-- <h3 class="novel-title"><a href="/fake.html">Fake</a></h3> -->
 <script>var s='<h3 class="novel-title"><a href="/fake.html">Fake</a></h3>';</script>
 <h3 class="novel-title other"><a title="A > B" href="/example-novel.html">Test &amp; <strong>Novel</strong></a></h3>
 <H3 class='novel-title'><a href='https://novelfull.com/second.html'>Second &#x2014; Novel</a></H3>
 <h3 class="novel-title"><a href="/example-novel.html">Duplicate</a></h3>
 <h3 class="novel-title"><a href="https://evil.example/evil.html">Untrusted</a></h3>
 <h3 class="other"><a href="/not-a-result.html">Other</a></h3>
 )";
 auto catalog=Catalog(results);
 assert(catalog.size()==2&&catalog[0].id=="example-novel");
 assert(catalog[0].title=="Test & Novel");
 assert(catalog[1].title=="Second \xe2\x80\x94 Novel");
 auto scoped=Catalog("<div id='list-page'><h3><a href='//novelfull.com/real.html'>Real title</a></h3></div><h3 class='novel-title'><a href='/sidebar.html'>Sidebar</a></h3>");
 assert(scoped.size()==1&&scoped[0].id=="real");
 assert(Catalog("<div id='list-page'></div><h3 class='novel-title'><a href='/sidebar.html'>Sidebar</a></h3>").empty());
 assert(Catalog("<h3 class='truyen-title'><a href='/real.html'>Real</a></h3>").size()==1);
 const string list=R"(
 <div class="latest"><a href="/example-novel/chapter-99.html">Latest</a></div>
 <div id="list-chapter"><ul class="list-chapter">
 <li><a href="/example-novel/chapter-1.html" title="Chapter 1">Chapter 1: Arrival</a></li>
 <li><a href="https://novelfull.com/example-novel/chapter-2.html"><span>Chapter 2</span>: Morning</a></li>
 </ul><ul class="list-chapter"><li><a href="/example-novel/chapter-3.html">Chapter 3</a></li><li><a href="/other/chapter-3.html">Other series</a></li></ul></div>
 <ul class="pagination"><li><a href="/example-novel.html?page=2">2</a></li><li class="last"><a href="?page=35">Last</a></li><li><a href="/other.html?page=999">Other</a></li></ul>
 )";
 auto chapters=Chapters(list,"example-novel");
 assert(chapters.size()==3&&chapters[0].id=="chapter-1"&&chapters[2].id=="chapter-3");
 assert(chapters[1].title=="Chapter 2: Morning");
 assert(Chapters("<div id='list-chapter'><a href='/example-novel/chapter-1.html'>One</a></div>","example-novel").size()==1);
 assert(LastPage(list,"/example-novel.html",1)==35);
 assert(LastPage("<a href='/search?keyword=test&amp;page=12'>Last</a>","/search",1)==12);
 assert(PageNumber("/test.html?page=4x")==0);
 string text;
 const string body=R"(<div class="menu">Navigation</div>
 <div id="chapter-content" class="chapter-c">
 <p>First &quot;sentence&quot; &amp; <em>word</em>.</p>
 <div class="ads-container"><div>Advertisement</div></div>
 <script>var fake = '<p>Not text</p>';</script>
 <p>Second paragraph. <span>It&#8217;s fine.</span><br>Another line.</p>
 <div><p>Nested real paragraph.</p></div>
 </div><p>Footer</p>)";
 assert(ChapterText(body,text));
 assert(text=="First \"sentence\" & word.\n\nSecond paragraph. It\xe2\x80\x99s fine.\nAnother line.\n\nNested real paragraph.");
 assert(!ChapterText("<div><p>Access denied</p></div>",text));
 assert(!ChapterText("<div id='chapter-content'><p>Truncated</p>",text));
 assert(!ChapterText("<div id='chapter-content'><div class='ads-container'>Advertisement</div></div>",text));
 assert(!ChapterText(string(kMaxHtml+1,'x'),text));
 assert(!ChapterText("<div id='chapter-content'>"+string(kMaxChapter+1,'x')+"</div>",text));
}
