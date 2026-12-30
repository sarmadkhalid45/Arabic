#include "cloud.h"
#include "win.h"
#include <cstring>
#include <memory>
#include <wincrypt.h>
#include <winhttp.h>

static std::string store() { return dataDir() + "\\cloud.dat"; }
void cloudForget() { DeleteFileW(wide(store()).c_str()); }
void cloudSave(const CloudAcc &a) {
    std::string s = a.url + "\n" + a.user + "\n" + a.pass;
    DATA_BLOB in{(DWORD)s.size(), (BYTE *)&s[0]}, out{};
    if (CryptProtectData(&in, L"FeatherCut", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) { writeFile(store(), std::string((char *)out.pbData, out.cbData)); LocalFree(out.pbData); }
}
bool cloudLoad(CloudAcc &a) {
    std::string s;
    if (!readFile(store(), s) || s.empty()) return false;
    DATA_BLOB in{(DWORD)s.size(), (BYTE *)&s[0]}, out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    std::string t((char *)out.pbData, out.cbData);
    LocalFree(out.pbData);
    size_t i = t.find('\n'), k = i == t.npos ? i : t.find('\n', i + 1);
    if (k == t.npos) return false;
    a = {t.substr(0, i), t.substr(i + 1, k - i - 1), t.substr(k + 1)};
    return true;
}

static std::string base64(const std::string &s) {
    static const char *T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    for (size_t i = 0; i < s.size(); i += 3) {
        unsigned v = (BYTE)s[i] << 16 | (i + 1 < s.size() ? (BYTE)s[i + 1] << 8 : 0) | (i + 2 < s.size() ? (BYTE)s[i + 2] : 0);
        o += T[v >> 18]; o += T[v >> 12 & 63]; o += i + 1 < s.size() ? T[v >> 6 & 63] : '='; o += i + 2 < s.size() ? T[v & 63] : '=';
    }
    return o;
}
static std::string enc(const std::string &s) {
    std::string o;
    char b[4];
    for (unsigned char c : s) if (isalnum(c) || strchr("-_.~", c)) o += (char)c; else { snprintf(b, sizeof b, "%%%02X", c); o += b; }
    return o;
}
static std::string dec(const std::string &s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) if (s[i] == '%' && i + 2 < s.size() && isxdigit((BYTE)s[i + 1]) && isxdigit((BYTE)s[i + 2])) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else o += s[i];
    return o;
}
struct Net { HINTERNET h = nullptr; Net(HINTERNET x = nullptr) : h(x) {} ~Net() { if (h) WinHttpCloseHandle(h); } Net(const Net &) = delete; operator HINTERNET() const { return h; } };

static std::string netError(DWORD e) {
    switch (e) {
    case ERROR_WINHTTP_NAME_NOT_RESOLVED: return "The server was not found. Check the address and the internet connection.";
    case ERROR_WINHTTP_CANNOT_CONNECT: return "The server does not answer. Check the address and the internet connection.";
    case ERROR_WINHTTP_TIMEOUT: return "The server took too long to answer.";
    case ERROR_WINHTTP_CONNECTION_ERROR: return "The connection was interrupted.";
    case ERROR_WINHTTP_SECURE_FAILURE: case ERROR_WINHTTP_SECURE_CHANNEL_ERROR:
        return "A secure connection could not be made. Check the date of this computer. On Windows 7, install all Windows updates; some servers no longer accept Windows 7.";
    }
    return "The connection failed (error " + std::to_string(e) + ").";
}
struct Req {
    std::string method, url, headers, body, bodyFile, saveTo;
    int status = 0;
    std::string answer;
};
static std::string send(const CloudAcc &a, Req &q, const CloudProgress *prog = nullptr) {
    std::wstring u = wide(q.url);
    URL_COMPONENTS c = {};
    wchar_t host[256], path[4096];
    c.dwStructSize = sizeof c; c.lpszHostName = host; c.dwHostNameLength = 256; c.lpszUrlPath = path; c.dwUrlPathLength = 4096;
    if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return "The address is not valid. It should look like https://example.com/dav";
    bool tls = c.nScheme == INTERNET_SCHEME_HTTPS;
    Net s(WinHttpOpen(L"FeatherCut", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0));
    if (!s) return netError(GetLastError());
    DWORD v = 0x800 | 0x2000;           // TLS 1.2 and 1.3; Windows 7 only knows 1.2
    if (!WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &v, sizeof v)) { v = 0x800; WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &v, sizeof v); }
    WinHttpSetTimeouts(s, 20000, 20000, 60000, 60000);
    Net k(WinHttpConnect(s, host, c.nPort, 0));
    if (!k) return netError(GetLastError());
    Net r(WinHttpOpenRequest(k, wide(q.method).c_str(), path, nullptr, nullptr, nullptr, (tls ? WINHTTP_FLAG_SECURE : 0) | WINHTTP_FLAG_ESCAPE_DISABLE));
    if (!r) return netError(GetLastError());
    v = WINHTTP_DISABLE_REDIRECTS;      // never hand the password to another address
    WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &v, sizeof v);
    std::wstring h = wide("Authorization: Basic " + base64(a.user + ":" + a.pass) + "\r\n" + q.headers);
    std::unique_ptr<FILE, int (*)(FILE *)> f(nullptr, fclose);
    int64_t len = (int64_t)q.body.size();
    if (!q.bodyFile.empty()) {
        f.reset(_wfopen(wide(q.bodyFile).c_str(), L"rb"));
        if (!f) return "The temporary file could not be read.";
        _fseeki64(f.get(), 0, SEEK_END); len = _ftelli64(f.get()); _fseeki64(f.get(), 0, SEEK_SET);
    }
    if (!WinHttpSendRequest(r, h.c_str(), (DWORD)-1, nullptr, 0, (DWORD)len, 0)) return netError(GetLastError());
    std::vector<char> b(1 << 16);
    DWORD n;
    if (f) {
        int64_t done = 0;
        size_t g;
        while ((g = fread(b.data(), 1, b.size(), f.get())) > 0) {
            if (!WinHttpWriteData(r, b.data(), (DWORD)g, &n)) return netError(GetLastError());
            done += g;
            if (prog && !(*prog)((double)done / len)) return "Cancelled";
        }
        if (done != len) return "The temporary file could not be read.";
    } else if (len && !WinHttpWriteData(r, q.body.data(), (DWORD)len, &n)) return netError(GetLastError());
    if (!WinHttpReceiveResponse(r, nullptr)) return netError(GetLastError());
    DWORD st = 0, z = sizeof st;
    WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &z, nullptr);
    q.status = (int)st;
    wchar_t cl[32] = {};
    z = sizeof cl;
    int64_t want = WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH, nullptr, cl, &z, nullptr) ? _wtoi64(cl) : -1, got = 0;
    bool save = !q.saveTo.empty() && st == 200;
    std::unique_ptr<FILE, int (*)(FILE *)> o(save ? _wfopen(wide(q.saveTo).c_str(), L"wb") : nullptr, fclose);
    if (save && !o) return "The file could not be created. Is the disk full?";
    for (;;) {
        if (!WinHttpReadData(r, b.data(), (DWORD)b.size(), &n)) return netError(GetLastError());
        if (!n) break;
        got += n;
        if (o) { if (fwrite(b.data(), 1, n, o.get()) != n) return "The file could not be written. Is the disk full?"; }
        else if (q.answer.size() < (8u << 20)) q.answer.append(b.data(), n);
        if (prog && save && !(*prog)(want > 0 ? std::min(1.0, (double)got / want) : 0)) return "Cancelled";
    }
    if (o && fclose(o.release())) return "The file could not be written. Is the disk full?";
    if (save && want >= 0 && got != want) return "The connection was interrupted.";
    switch (st) {
    case 401: return "The user name or password was not accepted. Many services need a separate \"app password\" for this.";
    case 403: return "The server does not allow this.";
    case 507: case 413: return "There is not enough space on the server, or the file is too big for it.";
    case 301: case 302: case 307: case 308: { wchar_t to[1024] = {}; z = sizeof to - 2; WinHttpQueryHeaders(r, WINHTTP_QUERY_LOCATION, nullptr, to, &z, nullptr); return "The server moved this address. Enter the new one instead:\n" + utf8(to); }
    }
    return "";
}
static std::string base(const CloudAcc &a) { std::string u = a.url; while (!u.empty() && u.back() == '/') u.pop_back(); return u + "/FeatherCut/"; }
static std::string origin(const std::string &u) { size_t i = u.find("://"); return u.substr(0, u.find('/', i == u.npos ? 0 : i + 3)); }
static std::string bad(int s) { return "The server answered with error " + std::to_string(s) + ". Check that the address is a WebDAV address."; }

// Finds <x:tag>...</x:tag> from position i on, whatever the namespace prefix.
static bool element(const std::string &x, const char *tag, size_t &i, std::string &out) {
    size_t n = strlen(tag);
    for (size_t p = i; (p = x.find('<', p)) != x.npos; p++) {
        size_t e = x.find_first_of(" >/\t\r\n", p + 1);
        if (e == x.npos || e == p + 1) continue;
        std::string name = x.substr(p + 1, e - p - 1);
        size_t c = name.find(':');
        if (c != name.npos) name.erase(0, c + 1);
        if (name.size() != n || _stricmp(name.c_str(), tag)) continue;
        std::string close = "</" + x.substr(p + 1, e - p - 1);
        size_t g = x.find('>', e), z = x.find(close, e);
        if (g == x.npos) return false;
        if (x[g - 1] == '/') { out.clear(); i = g; return true; }
        if (z == x.npos || z < g) return false;
        out = x.substr(g + 1, z - g - 1);
        i = z + close.size();
        return true;
    }
    return false;
}
static std::string unxml(std::string s) {
    static const char *const m[][2] = {{"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&#39;", "'"}, {"&amp;", "&"}};
    for (auto &r : m) for (size_t i = 0; (i = s.find(r[0], i)) != s.npos; i++) s.replace(i, strlen(r[0]), r[1]);
    return s;
}
std::string cloudList(const CloudAcc &a, std::vector<CloudItem> &out) {
    out.clear();
    for (int round = 0; round < 2; round++) {
        Req q;
        q.method = "PROPFIND"; q.url = base(a); q.headers = "Depth: 1\r\nContent-Type: application/xml; charset=utf-8\r\n";
        q.body = "<?xml version=\"1.0\" encoding=\"utf-8\"?><d:propfind xmlns:d=\"DAV:\"><d:prop><d:getcontentlength/><d:getlastmodified/></d:prop></d:propfind>";
        std::string e = send(a, q);
        if (!e.empty()) return e;
        if (q.status == 404 && !round) {        // first use: make the folder
            Req k;
            k.method = "MKCOL"; k.url = base(a);
            e = send(a, k);
            if (!e.empty()) return e;
            if (k.status != 201 && k.status != 200 && k.status != 405) return bad(k.status);
            continue;
        }
        if (q.status != 207) return bad(q.status);
        size_t i = 0;
        std::string r, t;
        while (element(q.answer, "response", i, r)) {
            CloudItem c;
            size_t p = 0;
            if (!element(r, "href", p, c.href)) continue;
            c.href = unxml(c.href);
            c.href.erase(0, c.href.find_first_not_of(" \r\n\t"));
            c.href.erase(c.href.find_last_not_of(" \r\n\t") + 1);
            c.name = dec(c.href.substr(c.href.find_last_of('/') + 1));
            if (c.name.size() < 7 || c.name.substr(c.name.size() - 6) != ".fcutz") continue;
            c.name.resize(c.name.size() - 6);
            for (char &ch : c.name) if ((BYTE)ch < 32 || strchr("\\/:*?\"<>|", ch)) ch = '_';
            // Only ever talk to the server the user entered.
            if (c.href[0] != '/') { if (origin(c.href) != origin(a.url)) continue; } else c.href = origin(a.url) + c.href;
            p = 0; if (element(r, "getcontentlength", p, t)) c.size = atof(t.c_str());
            p = 0; if (element(r, "getlastmodified", p, t)) c.date = t;      // "Tue, 02 Jan 2024 10:00:00 GMT"
            if (c.date.size() > 16) c.date = c.date.substr(5, 11);
            out.push_back(c);
        }
        std::sort(out.begin(), out.end(), [](const CloudItem &x, const CloudItem &y) { return _stricmp(x.name.c_str(), y.name.c_str()) < 0; });
        return "";
    }
    return bad(404);
}
std::string cloudUpload(const CloudAcc &a, const std::string &file, const std::string &name, const CloudProgress &p) {
    Req q;
    q.method = "PUT"; q.url = base(a) + enc(name + ".fcutz"); q.bodyFile = file; q.headers = "Content-Type: application/zip\r\n";
    std::string e = send(a, q, &p);
    if (!e.empty()) return e;
    if (q.status != 200 && q.status != 201 && q.status != 204) return bad(q.status);
    std::vector<CloudItem> l;           // do not trust the answer alone: the file must be there, whole
    e = cloudList(a, l);
    if (!e.empty()) return e;
    WIN32_FILE_ATTRIBUTE_DATA d{};
    GetFileAttributesExW(wide(file).c_str(), GetFileExInfoStandard, &d);
    double size = d.nFileSizeHigh * 4294967296.0 + d.nFileSizeLow;
    for (auto &i : l) if (i.name == name && i.size == size) return "";
    return "The server did not keep the whole file. Please try again.";
}
std::string cloudDownload(const CloudAcc &a, const CloudItem &i, const std::string &file, const CloudProgress &p) {
    Req q;
    q.method = "GET"; q.url = i.href; q.saveTo = file;
    std::string e = send(a, q, &p);
    return !e.empty() ? e : q.status == 200 ? "" : bad(q.status);
}
std::string cloudDelete(const CloudAcc &a, const CloudItem &i) {
    Req q;
    q.method = "DELETE"; q.url = i.href;
    std::string e = send(a, q);
    return !e.empty() ? e : q.status == 200 || q.status == 204 || q.status == 404 ? "" : bad(q.status);
}
