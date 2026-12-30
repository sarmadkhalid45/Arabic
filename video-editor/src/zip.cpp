#include "zip.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <zlib.h>
#ifdef _WIN32
#include "win.h"
static FILE *fop(const std::string &p, const wchar_t *m) { return _wfopen(wide(p).c_str(), m); }
static void mkd(const std::string &p) { CreateDirectoryW(wide(p).c_str(), nullptr); }
#define M(x) L##x
#define SEEK(f, o, w) _fseeki64(f, o, w)
#define TELL(f) _ftelli64(f)
#else
#include <sys/stat.h>
static FILE *fop(const std::string &p, const char *m) { return fopen(p.c_str(), m); }
static void mkd(const std::string &p) { mkdir(p.c_str(), 0755); }
#define M(x) x
#define SEEK(f, o, w) fseeko(f, o, w)
#define TELL(f) ftello(f)
#endif
using File = std::unique_ptr<FILE, int (*)(FILE *)>;
static const int64_t LIMIT = 0xFFFFFFF0ll;
static void le(std::string &s, uint32_t v, int n) { for (int i = 0; i < n; i++) s += (char)(v >> (8 * i)); }
static uint32_t rd(const uint8_t *p, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)p[i] << (8 * i); return v; }

std::string zipWrite(const std::string &out, const std::vector<ZipItem> &items, const ZipProgress &prog) {
    int64_t total = 1, done = 0;
    for (auto &i : items) if (!i.path.empty()) { File f(fop(i.path, M("rb")), fclose); if (!f) return "This file could not be read:\n" + i.path; SEEK(f.get(), 0, SEEK_END); total += TELL(f.get()); }
    if (total > LIMIT - (1 << 20)) return "The project and its files are larger than 4 GB, which is too big for one package.";
    File o(fop(out, M("wb")), fclose);
    if (!o) return "The package could not be created.";
    std::string dir;
    std::vector<uint8_t> buf(1 << 18);
    for (auto &i : items) {
        int64_t at = TELL(o.get());
        uint32_t crc = crc32(0, nullptr, 0);
        int64_t size = 0;
        std::string h;
        le(h, 0x04034b50, 4); le(h, 20, 2); le(h, 0x0800, 2); le(h, 0, 2); le(h, 0x21000000, 4);
        le(h, 0, 4); le(h, 0, 4); le(h, 0, 4); le(h, (uint32_t)i.name.size(), 2); le(h, 0, 2);
        h += i.name;
        if (fwrite(h.data(), 1, h.size(), o.get()) != h.size()) return "Writing the package failed. Is the disk full?";
        auto put = [&](const void *d, size_t n) { crc = crc32(crc, (const Bytef *)d, (uInt)n); size += n; done += n; return fwrite(d, 1, n, o.get()) == n; };
        if (i.path.empty()) { if (!put(i.data.data(), i.data.size())) return "Writing the package failed. Is the disk full?"; }
        else {
            File f(fop(i.path, M("rb")), fclose);
            if (!f) return "This file could not be read:\n" + i.path;
            size_t n;
            while ((n = fread(buf.data(), 1, buf.size(), f.get())) > 0) {
                if (!put(buf.data(), n)) return "Writing the package failed. Is the disk full?";
                if (!prog(std::min(1.0, (double)done / total))) return "Cancelled";
            }
            if (ferror(f.get())) return "This file could not be read:\n" + i.path;
        }
        std::string fix;
        le(fix, crc, 4); le(fix, (uint32_t)size, 4); le(fix, (uint32_t)size, 4);
        SEEK(o.get(), at + 14, SEEK_SET);
        fwrite(fix.data(), 1, 12, o.get());
        SEEK(o.get(), 0, SEEK_END);
        le(dir, 0x02014b50, 4); le(dir, 20, 2); le(dir, 20, 2); le(dir, 0x0800, 2); le(dir, 0, 2); le(dir, 0x21000000, 4); dir += fix;
        le(dir, (uint32_t)i.name.size(), 2); le(dir, 0, 2); le(dir, 0, 2); le(dir, 0, 2); le(dir, 0, 2); le(dir, 0, 4); le(dir, (uint32_t)at, 4); dir += i.name;
    }
    int64_t at = TELL(o.get());
    uint32_t n = (uint32_t)dir.size();
    le(dir, 0x06054b50, 4); le(dir, 0, 4); le(dir, (uint32_t)items.size(), 2); le(dir, (uint32_t)items.size(), 2); le(dir, n, 4); le(dir, (uint32_t)at, 4); le(dir, 0, 2);
    bool ok = fwrite(dir.data(), 1, dir.size(), o.get()) == dir.size() && !ferror(o.get());
    ok = fclose(o.release()) == 0 && ok;
    return ok ? "" : "Writing the package failed. Is the disk full?";
}

// Names come from outside: only plain relative paths below the target folder are accepted.
static bool safeName(const std::string &n) {
    if (n.empty() || n[0] == '/' || n.size() > 400) return false;
    size_t i = 0;
    while (i <= n.size()) {
        size_t e = std::min(n.find('/', i), n.size());
        std::string p = n.substr(i, e - i);
        if (p == ".." || p == "." || (p.empty() && e != n.size())) return false;
        if (!p.empty() && (p.back() == '.' || p.back() == ' ')) return false;
        for (char c : p) if ((unsigned char)c < 32 || strchr("\\:*?\"<>|", c)) return false;
        i = e + 1;
    }
    return true;
}
std::string zipExtract(const std::string &zip, const std::string &dir, const ZipProgress &prog) {
    const std::string bad = "This file is damaged or is not a ZIP package.";
    File f(fop(zip, M("rb")), fclose);
    if (!f) return "The package could not be opened.";
    SEEK(f.get(), 0, SEEK_END);
    int64_t size = TELL(f.get());
    std::vector<uint8_t> t((size_t)std::min<int64_t>(size, 66000));
    SEEK(f.get(), size - (int64_t)t.size(), SEEK_SET);
    if (t.size() < 22 || fread(t.data(), 1, t.size(), f.get()) != t.size()) return bad;
    size_t e = t.size() - 22;
    while (rd(&t[e], 4) != 0x06054b50) if (e-- == 0) return bad;
    uint32_t count = rd(&t[e + 10], 2), len = rd(&t[e + 12], 4), off = rd(&t[e + 16], 4);
    if ((int64_t)off + len > size || len > 64u << 20) return bad;
    std::vector<uint8_t> d(len + 46);
    SEEK(f.get(), off, SEEK_SET);
    if (fread(d.data(), 1, len, f.get()) != len) return bad;
    mkd(dir);
    int64_t total = 1, done = 0;
    std::vector<uint8_t> in(1 << 17), out(1 << 18);
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0, p = 0; i < count; i++) {
        if (p + 46 > len || rd(&d[p], 4) != 0x02014b50) return bad;
        uint32_t method = rd(&d[p + 10], 2), crc = rd(&d[p + 16], 4), cs = rd(&d[p + 20], 4), us = rd(&d[p + 24], 4), nl = rd(&d[p + 28], 2), at = rd(&d[p + 42], 4);
        if (p + 46 + nl > len) return bad;
        std::string name((char *)&d[p + 46], nl);
        p += 46 + nl + rd(&d[p + 30], 2) + rd(&d[p + 32], 2);
        if (!pass) { total += us; continue; }
        if (!safeName(name)) return bad;
        for (size_t s = name.find('/'); s != std::string::npos; s = name.find('/', s + 1)) mkd(dir + "/" + name.substr(0, s));
        if (name.back() == '/') continue;
        if (method != 0 && method != 8) return "This package uses an unsupported compression method.";
        uint8_t h[30];
        SEEK(f.get(), at, SEEK_SET);
        if (fread(h, 1, 30, f.get()) != 30 || rd(h, 4) != 0x04034b50) return bad;
        SEEK(f.get(), (int64_t)at + 30 + rd(h + 26, 2) + rd(h + 28, 2), SEEK_SET);
        File o(fop(dir + "/" + name, M("wb")), fclose);
        if (!o) return "A file could not be written:\n" + name;
        z_stream z = {};
        if (method == 8 && inflateInit2(&z, -15) != Z_OK) return "Not enough memory.";
        struct End { z_stream *z; bool on; ~End() { if (on) inflateEnd(z); } } end{&z, method == 8};
        uint32_t c = crc32(0, nullptr, 0);
        int64_t left = cs, got = 0;
        int st = Z_OK;
        while (left > 0 && st != Z_STREAM_END) {
            size_t n = fread(in.data(), 1, (size_t)std::min<int64_t>(left, in.size()), f.get());
            if (!n) return bad;
            left -= n;
            z.next_in = in.data(); z.avail_in = (uInt)n;
            do {
                const uint8_t *src = in.data();
                size_t m = n;
                if (method == 8) {
                    z.next_out = out.data(); z.avail_out = (uInt)out.size();
                    st = inflate(&z, Z_NO_FLUSH);
                    if (st != Z_OK && st != Z_STREAM_END && st != Z_BUF_ERROR) return bad;
                    src = out.data(); m = out.size() - z.avail_out;
                }
                got += m;
                if (got > us) return bad;           // larger than announced
                c = crc32(c, src, (uInt)m);
                if (fwrite(src, 1, m, o.get()) != m) return "Writing a file failed. Is the disk full?";
                done += m;
            } while (method == 8 && z.avail_out == 0 && st != Z_STREAM_END);
            if (!prog(std::min(1.0, (double)done / total))) return "Cancelled";
        }
        if (got != us || c != crc) return bad;
        if (fclose(o.release())) return "Writing a file failed. Is the disk full?";
    }
    return "";
}
