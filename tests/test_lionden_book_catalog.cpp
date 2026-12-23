#include <cassert>
#include "lionden_book_catalog.h"
using namespace lionden_books;
int main(){
 assert(Id("http://www.gutenberg.org/ebooks/1342.opds")=="1342");
 assert(Id("https://www.gutenberg.org/ebooks/42")=="42");
 assert(Id("urn:gutenberg:42:3")=="42");
 assert(Id("urn:gutenberg:42")=="42");
 assert(Id("urn:gutenberg:42:evil").empty());
 assert(Id("https://www.gutenberg.org.evil/ebooks/42").empty());
 assert(Id("https://www.gutenberg.org/ebooks/42/../10").empty());
 assert(TrustedUrl("//evil.com/1").empty());
 assert(TrustedUrl("http://www.gutenberg.org/cache/epub/42/pg42.epub")=="https://www.gutenberg.org/cache/epub/42/pg42.epub");
 assert(LocalId(LocalFile("1"))=="1"&&LocalId("other.epub").empty());
 assert(LocalId("gutenberg-01.epub").empty());
 assert(EncodeQuery("Pride & Prejudice?")=="Pride%20%26%20Prejudice%3F");
 Feed f;
 const string fixture=R"(<feed xmlns="http://www.w3.org/2005/Atom">
 <link rel="next" href="/ebooks/search.opds/?query=pride&amp;start_index=26"/>
 <entry><id>http://www.gutenberg.org/ebooks/1342.opds</id>
 <title>Pride &amp; Prejudice</title><author><name>Jane Austen</name></author>
 <link rel="http://opds-spec.org/acquisition" type="application/epub+zip" href="/ebooks/1342.epub.images"/>
 </entry>
 <entry><id>https://www.gutenberg.org/ebooks/42.opds</id><title>Book 2</title><content type="text">Author</content>
 <link rel="http://opds-spec.org/acquisition" type="application/epub+zip" href="https://evil.com/42.epub"/></entry>
 <entry><id>https://www.gutenberg.org/ebooks/42.opds</id><title>Duplicate</title></entry>
 </feed>)";
 assert(Parse(fixture,f)&&f.entries.size()==2);
 assert(f.entries[0].title=="Pride & Prejudice"&&f.entries[0].author=="Jane Austen");
 assert(f.entries[0].epub=="https://www.gutenberg.org/ebooks/1342.epub.images");
 assert(f.entries[1].epub.empty()&&f.entries[1].author=="Author");
 assert(f.next=="https://www.gutenberg.org/ebooks/search.opds/?query=pride&start_index=26");
 assert(Parse(R"(<entry><id>https://www.gutenberg.org/ebooks/2.opds</id><title>Book</title></entry>)",f)&&f.entries.size()==1);
 // The detail feed has separate entries for format variants, identified by URN.
 assert(Parse(R"(<feed><entry><id>urn:gutenberg:42:1</id><title>Fixture Book</title>
 <link rel="http://opds-spec.org/acquisition" type="application/x-mobipocket-ebook" href="/ebooks/42.kindle.images"/></entry>
 <entry><id>urn:gutenberg:42:3</id><title>Fixture Book</title>
 <link rel="http://opds-spec.org/acquisition" type="application/epub+zip" href="/ebooks/42.epub.images"/></entry></feed>)",f));
 assert(f.entries.size()==1&&f.entries[0].id=="42"&&f.entries[0].epub=="https://www.gutenberg.org/ebooks/42.epub.images");
 assert(!Parse("<html></html>",f)&&f.entries.empty());
 assert(!Parse("<feed><entry>",f)&&f.entries.empty());
 assert(!Parse("<!DOCTYPE feed [<!ENTITY x 'test'>]><feed>&x;</feed>",f));
 assert(!Parse(string(kMaxFeed+1,'x'),f));
}
