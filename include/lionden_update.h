#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace lionden_update {
constexpr const char *repo = "https://github.com/NathaTheLion/NathasReader/releases/";
constexpr const char *title_id = "000400000F7B1900";
constexpr uint64_t max_bytes = 256ull * 1024 * 1024;
constexpr size_t max_manifest = 512;

inline bool decimal(const std::string &s, uint64_t max, uint64_t &out) {
    if (s.empty() || (s.size() > 1 && s[0] == '0')) return false;
    out = 0;
    for (char c : s) {
        if (c < '0' || c > '9' || out > max / 10 ||
            (out == max / 10 && uint64_t(c - '0') > max % 10)) return false;
        out = out * 10 + c - '0';
    }
    return true;
}
inline bool version(const std::string &s, uint16_t &out) {
    size_t a = s.find('.'), b = s.rfind('.');
    uint64_t x, y, z;
    if (a == std::string::npos || a == b ||
        !decimal(s.substr(0, a), 63, x) ||
        !decimal(s.substr(a + 1, b - a - 1), 63, y) ||
        !decimal(s.substr(b + 1), 15, z)) return false;
    out = uint16_t((x << 10) | (y << 4) | z);
    return true;
}
struct Manifest {
    std::string name, sha256;
    uint16_t number = 0;
    uint64_t size = 0;
};
inline bool parse(const std::string &s, Manifest &out) {
    if (s.size() > max_manifest) return false;
    std::string fields[5];
    size_t pos = 0;
    for (auto &field : fields) {
        size_t end = s.find('\n', pos);
        if (end == std::string::npos) return false;
        field = s.substr(pos, end - pos);
        pos = end + 1;
    }
    Manifest m;
    if (pos != s.size() || fields[0] != "LIONDEN_UPDATE_V1" ||
        !version(fields[1], m.number) || fields[2] != title_id ||
        !decimal(fields[3], max_bytes, m.size) || m.size < 0x3000 ||
        fields[4].size() != 64) return false;
    for (char c : fields[4])
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    m.name = fields[1]; m.sha256 = fields[4]; out = m;
    return true;
}
inline std::string manifest_url() { return std::string(repo) + "latest/download/LionDen-update.txt"; }
inline std::string cia_url(const Manifest &m) { return std::string(repo) + "download/lionden-v" + m.name + "/LionDen.cia"; }
inline uint64_t le(const unsigned char *p, size_t n) {
    uint64_t v = 0; for (size_t i = 0; i < n; ++i) v |= uint64_t(p[i]) << (8 * i); return v;
}
inline uint64_t be(const unsigned char *p, size_t n) {
    uint64_t v = 0; for (size_t i = 0; i < n; ++i) v = (v << 8) | p[i]; return v;
}
inline uint64_t align64(uint64_t n) { return (n + 63) & ~uint64_t(63); }
// Check both title IDs and the TMD version before invoking the installer.
// Read accepts a bounded offset, buffer and byte count.
template<class Read> bool identity(const Manifest &m, Read read) {
    unsigned char h[32], sig[4], t[8], ncch[32];
    if (!read(0, h, sizeof h) || le(h,4) != 0x2020) return false;
    const uint64_t start = align64(align64(align64(le(h,4)) + le(h+8,4)) + le(h+12,4));
    const uint64_t tmd = le(h+16,4), content = align64(start + tmd), size = le(h+24,8);
    if (tmd < 4 || content > m.size || size > m.size - content || size < 288 ||
        !read(start,sig,4)) return false;
    uint64_t off = 0;
    switch (be(sig,4)) {
        case 0x10003: off = 0x240; break;
        case 0x10004: off = 0x140; break;
        case 0x10005: off = 0x80; break;
        default: return false;
    }
    constexpr uint64_t id = 0x000400000F7B1900ull;
    if (off + 0x9e > tmd || !read(start+off+76,t,8) || be(t,8)!=id ||
        !read(start+off+0x9c,t,2) || be(t,2)!=m.number ||
        !read(content+256,ncch,32)) return false;
    return ncch[0]=='N' && ncch[1]=='C' && ncch[2]=='C' && ncch[3]=='H' &&
           le(ncch+24,8)==id;
}
} // namespace lionden_update
