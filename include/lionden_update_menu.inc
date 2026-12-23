// Only run in a fresh CIA process, before any of the reader/player services.
#include "lionden_update.h"
#include "app/version.h"
#include <mbedtls/version.h>
#include <mbedtls/sha256.h>

namespace lionden_update {
static const char *part = "sdmc:/3ds/LionDen/LionDen-update.cia.part";
static const char *staged = "sdmc:/3ds/LionDen/LionDen-update.cia";

static void screen(const std::string &title, const std::string &detail,
                   const std::string &help, int percent = -1) {
    using namespace m3;
    Canvas top(GFX_TOP), bottom(GFX_BOTTOM);
    top.rect(0,0,400,240,bg); bottom.rect(0,0,320,240,bg);
    top.mark(180,18,40);
    top.type(20,73,title,red,ink::large);
    size_t pos = 0;
    for (int y=111; pos<detail.size() && y<183; y+=16) {
        size_t end = std::min(pos+48,detail.find('\n',pos));
        top.label(20,y,detail.substr(pos,end-pos),white);
        pos = end + (end<detail.size() && detail[end]=='\n');
    }
    if (percent >= 0) {
        top.rect(20,194,360,6,panel);
        top.rect(20,194,360*std::min(percent,100)/100,6,red);
        top.label(20,216,std::to_string(percent)+"%",muted);
    }
    bottom.label(16,30,"Lion's Den  |  v" VERSION,red);
    bottom.rect(8,78,304,68,panel);
    bottom.label(18,107,help,white);
    gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
}
static bool wait_choice(bool confirm) {
    bool released = false;
    while (aptMainLoop()) {
        hidScanInput();
        if (!released) {
            released = !(hidKeysHeld() & (KEY_A|KEY_B|KEY_START|KEY_SELECT|KEY_TOUCH));
        } else {
            u32 keys=hidKeysDown();
            if (keys & (KEY_B|KEY_START)) return false;
            if (keys & KEY_A) return confirm;
        }
        gspWaitForVBlank();
    }
    return false;
}
static void message(const std::string &title, const std::string &detail) {
    screen(title,detail,"A / B  Continue");
    wait_choice(false);
}
struct Net {
    bool rom=false, soc=false, curl=false;
    void *buffer=nullptr;
    CURL *easy=nullptr;
    ~Net() {
        if (easy) curl_easy_cleanup(easy);
        if (curl) curl_global_cleanup();
        if (soc) socExit();
        free(buffer);
        if (rom) romfsExit();
    }
    bool init() {
        rom=R_SUCCEEDED(romfsInit()); if (!rom) return false;
        buffer=memalign(4096,1024*1024); if (!buffer) return false;
        soc=R_SUCCEEDED(socInit((u32*)buffer,1024*1024)); if (!soc) return false;
        curl=curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK; if (!curl) return false;
        easy=curl_easy_init(); return easy!=nullptr;
    }
};
struct Transfer {
    std::string text;
    FILE *file=nullptr;
    uint64_t count=0, limit=0, last=0;
    bool cancelled=false;
};
static size_t receive(char *p,size_t width,size_t n,void *opaque) {
    auto &t=*static_cast<Transfer*>(opaque);
    if (width && n > (t.limit-t.count)/width) return 0;
    size_t bytes=width*n;
    if (t.file) { if (fwrite(p,1,bytes,t.file)!=bytes) return 0; }
    else t.text.append(p,bytes);
    t.count+=bytes; return bytes;
}
static int progress(void *opaque,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    auto &t=*static_cast<Transfer*>(opaque);
    hidScanInput();
    if (!aptMainLoop() || (hidKeysDown()&(KEY_B|KEY_START))) {
        t.cancelled=true; return 1;
    }
    uint64_t now=osGetTime();
    if (t.file && now-t.last>=250) {
        screen("Downloading update","Keep Wi-Fi connected.","B  Cancel",int(t.count*100/t.limit));
        t.last=now;
    }
    return 0;
}
static bool fetch(Net &net,const std::string &url,Transfer &t,long timeout) {
    CURL *h=net.easy;
    curl_easy_reset(h);
    curl_easy_setopt(h,CURLOPT_URL,url.c_str());
    curl_easy_setopt(h,CURLOPT_CAINFO,"romfs:/ca.pem");
    curl_easy_setopt(h,CURLOPT_SSL_VERIFYPEER,1L);
    curl_easy_setopt(h,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(h,CURLOPT_PROTOCOLS_STR,"https");
    curl_easy_setopt(h,CURLOPT_REDIR_PROTOCOLS_STR,"https");
    curl_easy_setopt(h,CURLOPT_FOLLOWLOCATION,1L);
    curl_easy_setopt(h,CURLOPT_MAXREDIRS,4L);
    curl_easy_setopt(h,CURLOPT_CONNECTTIMEOUT,5L);
    curl_easy_setopt(h,CURLOPT_TIMEOUT,timeout);
    curl_easy_setopt(h,CURLOPT_LOW_SPEED_LIMIT,128L);
    curl_easy_setopt(h,CURLOPT_LOW_SPEED_TIME,20L);
    curl_easy_setopt(h,CURLOPT_USERAGENT,"LionDen/" VERSION);
    curl_easy_setopt(h,CURLOPT_ACCEPT_ENCODING,"identity");
    curl_easy_setopt(h,CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(h,CURLOPT_WRITEDATA,&t);
    curl_easy_setopt(h,CURLOPT_XFERINFOFUNCTION,progress);
    curl_easy_setopt(h,CURLOPT_XFERINFODATA,&t);
    curl_easy_setopt(h,CURLOPT_NOPROGRESS,0L);
    auto rc=curl_easy_perform(h);
    long status=0; curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&status);
    return rc==CURLE_OK && status==200 && !t.cancelled;
}
static bool powered() {
    u8 battery=0; bool charging=false, approx=false;
    return battery_utils::ReadBatteryState(&battery,&charging,&approx) && (charging || battery>=25);
}
static bool verify_file(FILE *f,const Manifest &m,unsigned char *buf) {
    if (!f || fseek(f,0,SEEK_END) || ftell(f)!=long(m.size)) return false;
    auto read=[&](uint64_t off,unsigned char *data,size_t len) {
        return off<=m.size && len<=m.size-off && !fseek(f,long(off),SEEK_SET) && fread(data,1,len,f)==len;
    };
    if (!identity(m,read) || fseek(f,0,SEEK_SET)) return false;
    mbedtls_sha256_context sha; mbedtls_sha256_init(&sha);
#if MBEDTLS_VERSION_MAJOR >= 3
    int rc=mbedtls_sha256_starts(&sha,0);
#else
    int rc=mbedtls_sha256_starts_ret(&sha,0);
#endif
    uint64_t remaining=m.size;
    while (!rc && remaining) {
        size_t n=size_t(std::min<uint64_t>(remaining,65536));
        if (fread(buf,1,n,f)!=n) { rc=-1; break; }
#if MBEDTLS_VERSION_MAJOR >= 3
        rc=mbedtls_sha256_update(&sha,buf,n);
#else
        rc=mbedtls_sha256_update_ret(&sha,buf,n);
#endif
        remaining-=n;
        if (!aptMainLoop()) { rc=-1; break; }
    }
    unsigned char hash[32];
#if MBEDTLS_VERSION_MAJOR >= 3
    if (!rc) rc=mbedtls_sha256_finish(&sha,hash);
#else
    if (!rc) rc=mbedtls_sha256_finish_ret(&sha,hash);
#endif
    mbedtls_sha256_free(&sha);
    if (rc) return false;
    std::string hex;
    for (unsigned char b:hash) { hex+="0123456789abcdef"[b>>4]; hex+="0123456789abcdef"[b&15]; }
    return hex==m.sha256;
}
static bool install(const Manifest &m,unsigned char *buf) {
    FILE *f=fopen(staged,"rb");
    if (!f) return false;
    Result rc=amInit();
    if (R_FAILED(rc)) { fclose(f); return false; }
    Handle handle=0;
    rc=AM_StartCiaInstall(MEDIATYPE_SD,&handle);
    if (R_SUCCEEDED(rc)) {
        uint64_t offset=0; uint64_t last=0;
        while (offset<m.size) {
            const size_t n=size_t(std::min<uint64_t>(m.size-offset,65536));
            if (fread(buf,1,n,f)!=n || !aptMainLoop()) { rc=-1; break; }
            u32 written=0;
            rc=FSFILE_Write(handle,&written,offset,buf,n,0);
            if (R_FAILED(rc) || written!=n) { rc=-1; break; }
            offset+=n;
            if (osGetTime()-last>=250) {
                screen("Installing update","Do not turn off the console.","Please wait",int(offset*100/m.size));
                last=osGetTime();
            }
        }
        if (R_SUCCEEDED(rc)) rc=AM_FinishCiaInstall(handle);
        else AM_CancelCIAInstall(handle);
    }
    amExit(); fclose(f);
    return R_SUCCEEDED(rc);
}
} // namespace lionden_update

bool LionDenUpdate(bool automatic) {
    using namespace lionden_update;
    if (envIsHomebrew()) return false;
    screen("Checking for updates","Looking for the latest Lion's Den release.","B  Skip");
    Manifest m;
    {
        Net net;
        Transfer metadata; metadata.limit=max_manifest;
        if (!net.init() || !fetch(net,manifest_url(),metadata,8) || !parse(metadata.text,m)) {
            if (!automatic && !metadata.cancelled && !aptShouldClose())
                message("Update unavailable","Check Wi-Fi and try again later.");
            return false;
        }
        uint16_t current=0;
        if (!version(VERSION,current) || m.number<=current) {
            if (!automatic) message("You're up to date","Installed version: " VERSION);
            return false;
        }
        screen("Update available","Version " VERSION " -> "+m.name+"\nDownload: "+std::to_string((m.size+1048575)>>20)+" MB\nConnect the charger before installing.",
               "A  Download & install    B  Later");
        if (!wait_choice(true)) return false;
        uint64_t free_bytes=0;
        if (!powered()) { message("Charge your console","Connect the charger or charge above 25%."); return false; }
        if (!sd_space_query::Query(&free_bytes,nullptr) || free_bytes<2*m.size+8*1024*1024) {
            message("Not enough SD space","Free space for download and installation."); return false;
        }
        Transfer data; data.limit=m.size;
        data.file=fopen(part,"wb");
        if (!data.file) { message("SD card error","Unable to create update file."); return false; }
        screen("Downloading update","Keep Wi-Fi connected.","B  Cancel",0);
        bool ok=fetch(net,cia_url(m),data,900);
        if (fclose(data.file)) ok=false;
        if (!ok || data.count!=m.size) {
            remove(part);
            if (!data.cancelled && !aptShouldClose()) message("Download failed","No changes installed. Try again later.");
            return false;
        }
    }
    unsigned char *buf=(unsigned char*)malloc(65536);
    if (!buf) { remove(part); message("Out of memory","No changes installed."); return false; }
    screen("Verifying update","Checking the title, version and SHA-256.","Please wait");
    FILE *f=fopen(part,"rb");
    const bool verified=verify_file(f,m,buf);
    if (f) fclose(f);
    if (!verified) {
        remove(part); free(buf);
        if (!aptShouldClose()) message("Verification failed","No changes installed.");
        return false;
    }
    remove(staged);
    if (rename(part,staged)) {
        free(buf); message("SD card error","Unable to save verified update."); return false;
    }
    if (!powered()) {
        free(buf); message("Charge your console","Verified CIA saved on SD:\n/3ds/LionDen/LionDen-update.cia"); return false;
    }
    screen("Installing update","Keep the console on until finished.","Please wait",0);
    const bool installed=install(m,buf); free(buf);
    if (!installed) {
        if (!aptShouldClose()) message("Install not completed","Verified CIA saved on SD. Install with FBI:\n/3ds/LionDen/LionDen-update.cia");
        return false;
    }
    remove(staged);
    aptClearChainloader();
    message("Update installed","Version "+m.name+" ready. Reopen Lion's Den from HOME.");
    return true;
}
