#include "captions.h"
#include "media.h"
#include "render.h"
#include "win.h"
#include "zip.h"
#include <cmath>
#include <cstring>

static std::string exeDir() { wchar_t b[2048] = {}; GetModuleFileNameW(nullptr, b, 2047); std::string s = utf8(b); return s.substr(0, s.find_last_of('\\')); }
static bool exists(const std::string &p) { return GetFileAttributesW(wide(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::vector<std::string> subdirs(const std::string &d) {
    std::vector<std::string> o;
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW(wide(d + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return o;
    do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != '.') o.push_back(utf8(f.cFileName)); while (FindNextFileW(h, &f));
    FindClose(h);
    return o;
}
static bool isModel(const std::string &d) { return exists(d + "\\am\\final.mdl") || exists(d + "\\final.mdl"); }
std::vector<SpeechModel> speechModels() {
    std::vector<SpeechModel> o;
    for (auto &base : {exeDir() + "\\captions", dataDir() + "\\speech"}) for (auto &n : subdirs(base)) {
        std::string d = base + "\\" + n;
        if (isModel(d)) { o.push_back({n, d}); continue; }
        for (auto &k : subdirs(d)) if (isModel(d + "\\" + k)) { o.push_back({n, d + "\\" + k}); break; }     // packs usually hold one folder
    }
    return o;
}
std::string addSpeechModel(const std::string &zip, const std::function<bool(double)> &prog) {
    std::string n = zip.substr(zip.find_last_of("\\/") + 1);
    n = n.substr(0, n.rfind('.'));
    std::string base = dataDir() + "\\speech", d = base + "\\" + n;
    CreateDirectoryW(wide(base).c_str(), nullptr);
    if (exists(d)) return "This language is already installed.";
    std::string e = zipExtract(zip, d, prog);
    if (e.empty()) { bool ok = isModel(d); for (auto &k : subdirs(d)) ok = ok || isModel(d + "\\" + k); if (!ok) e = "This ZIP file is not a Vosk language model."; }
    if (!e.empty()) removeTree(d);
    return e;
}

// ---- main program side ----
std::string hearWords(const Project &p, const SpeechModel &m, std::vector<Word> &out, const std::function<bool(double)> &prog) {
    wchar_t exe[2048] = {};
    GetModuleFileNameW(nullptr, exe, 2047);
    std::string id = dataDir() + "\\hear" + std::to_string(GetCurrentProcessId()), in = id + ".fcut", res = id + ".txt";
    struct Clean { std::string a, b; ~Clean() { DeleteFileW(wide(a).c_str()); DeleteFileW(wide(b).c_str()); } } clean{in, res};
    if (!writeFile(in, p.save())) return "The temporary folder is full or cannot be written.";
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &sa, 0)) return "The caption engine could not be started.";
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {};
    si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = w;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --captions \"" + wide(in) + L"\" \"" + wide(m.dir) + L"\" \"" + wide(res) + L"\"";
    bool ok = CreateProcessW(exe, &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi);
    CloseHandle(w);
    if (!ok) { CloseHandle(r); return "The caption engine could not be started."; }
    std::string buf;
    double f = 0;
    bool stop = false;
    for (;;) {
        DWORD n = 0;
        bool ended = WaitForSingleObject(pi.hProcess, 60) == WAIT_OBJECT_0;
        while (PeekNamedPipe(r, nullptr, 0, nullptr, &n, nullptr) && n) {
            char b[512];
            if (!ReadFile(r, b, std::min<DWORD>(n, sizeof b), &n, nullptr) || !n) break;
            buf.append(b, n);
        }
        size_t e = buf.rfind('\n');
        if (e != std::string::npos) { size_t s = e ? buf.rfind('\n', e - 1) : std::string::npos; f = atof(buf.c_str() + (s == std::string::npos ? 0 : s + 1)); buf.erase(0, e + 1); }
        if (ended) break;
        if (!prog(f)) { stop = true; TerminateProcess(pi.hProcess, 99); WaitForSingleObject(pi.hProcess, 5000); break; }
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(r);
    if (stop) return "Cancelled";
    if (code == 4) return "The caption engine is missing. Keep the \"captions\" folder next to the program.";
    if (code == 5) return "This language pack could not be loaded. It may be damaged or too big for this computer's memory.";
    std::string t;
    if (code || !readFile(res, t)) return "The caption engine stopped unexpectedly. This computer may have too little free memory, or a processor that the engine does not support.";
    bool first = true;
    for (size_t i = 0; i < t.size();) {
        size_t e = std::min(t.find('\n', i), t.size());
        std::string l = t.substr(i, e - i);
        i = e + 1;
        if (l.empty()) { first = true; continue; }
        Word q{0, 0, "", first};
        char *z;
        q.s = strtod(l.c_str(), &z); q.e = strtod(z, &z);
        while (*z == ' ') z++;
        q.w = z;
        if (q.w.empty() || q.w[0] == '<' || q.w[0] == '[') continue;     // "<unk>", noises
        out.push_back(q);
        first = false;
    }
    return "";
}
static int letters(const std::string &s) { int n = 0; for (char c : s) n += ((unsigned char)c & 0xC0) != 0x80; return n; }
std::vector<Clip> captionLines(const std::vector<Word> &w, int maxChars, bool english) {
    std::vector<Clip> o;
    int n = 0;
    double last = 0;
    for (auto &q : w) {
        std::string s = q.w;
        if (english && (s == "i" || s.compare(0, 2, "i'") == 0)) s[0] = 'I';
        bool br = o.empty() || q.first || q.s - last > 0.5 || n + 1 + letters(s) > maxChars || q.e - o.back().start > 4.5;
        if (br) {
            if (!o.empty()) o.back().dur = std::max(last - o.back().start, 0.3);
            Clip c;
            c.kind = CK_TEXT; c.start = q.s; c.text.clear();
            o.push_back(c);
            n = 0;
            if (q.first && s[0] >= 'a' && s[0] <= 'z') s[0] -= 32;
        }
        if (n) o.back().text += ' ', n++;
        o.back().text += s; n += letters(s);
        last = q.e;
    }
    if (!o.empty()) o.back().dur = std::max(last - o.back().start, 0.3);
    // Leave each line up a little longer for reading, without touching the next one.
    for (size_t i = 0; i < o.size(); i++) {
        double lim = i + 1 < o.size() ? o[i + 1].start : 1e18, e = o[i].start + o[i].dur;
        o[i].dur = std::max(0.05, std::min(lim, lim - e < 0.5 ? lim : e + 0.4) - o[i].start);
    }
    return o;
}

// ---- helper process side ----
static void words(const char *j, std::string &out) {        // reads the engine's JSON: [{"conf","end","start","word"}...]
    const char *q = strstr(j, "\"result\"");
    if (!q) return;
    bool any = false;
    while ((q = strchr(q, '{'))) {
        const char *e = strstr(q, "\"end\""), *s = strstr(q, "\"start\""), *w = strstr(q, "\"word\"");
        if (!e || !s || !w || !(e = strchr(e, ':')) || !(s = strchr(s, ':')) || !(w = strchr(w + 6, '"'))) break;
        const char *z = ++w;
        std::string t;
        while (*z && *z != '"') { if (*z == '\\' && z[1]) z++; t += *z++; }
        char b[64];
        snprintf(b, sizeof b, "%.3f %.3f ", atof(s + 1), atof(e + 1));
        out += b + t + "\n";
        any = true;
        q = z;
    }
    if (any) out += "\n";
}
int captionsCli(int n, wchar_t **v) {
    HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
    std::string s;
    Project p;
    if (n < 5 || !readFile(utf8(v[2]), s) || !p.load(s)) return 2;
    for (auto &m : p.media) if (!probeMedia(*m)) m->missing = true;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
#ifdef _WIN64
    std::string dll = exeDir() + "\\captions\\engine64\\libvosk.dll";
#else
    std::string dll = exeDir() + "\\captions\\engine32\\libvosk.dll";
#endif
    HMODULE h = LoadLibraryExW(wide(dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) return 4;
#define FN(ret, name, ...) auto name = reinterpret_cast<ret (*)(__VA_ARGS__)>(reinterpret_cast<void *>(GetProcAddress(h, "vosk_" #name)))
    FN(void, set_log_level, int); FN(void *, model_new, const char *); FN(void *, recognizer_new, void *, float); FN(void, recognizer_set_words, void *, int);
    FN(int, recognizer_accept_waveform_s, void *, const short *, int); FN(const char *, recognizer_result, void *); FN(const char *, recognizer_final_result, void *);
#undef FN
    if (!set_log_level || !model_new || !recognizer_new || !recognizer_set_words || !recognizer_accept_waveform_s || !recognizer_result || !recognizer_final_result) return 4;
    set_log_level(-1);
    std::wstring out = v[4];
    if (!SetCurrentDirectoryW(v[3])) return 5;      // the engine cannot open paths with non-Latin letters, "." always works
    void *m = model_new("."), *r = m ? recognizer_new(m, 16000) : nullptr;
    if (!r) return 5;
    recognizer_set_words(r, 1);
    // 48 kHz stereo -> 16 kHz mono through a short low-pass filter
    const int T = 48, N = 9600;
    float fir[T], sum = 0;
    for (int i = 0; i < T; i++) { float x = i - (T - 1) / 2.f, a = 6.2831853f * 7200 / 48000 * x; sum += fir[i] = (fabsf(x) < 1e-3f ? 1 : sinf(a) / a) * (0.54f - 0.46f * cosf(6.2831853f * i / (T - 1))); }
    std::vector<float> st(N * 2), mono(T + N, 0.f);
    std::vector<short> pcm(N / 3);
    Mixer mx;
    std::string res;
    int64_t total = (int64_t)ceil(p.duration() * 48000);
    for (int64_t at = 0; at < total + 24000; at += N) {
        mx.mix(p, at, N, st.data());
        memmove(&mono[0], &mono[N], T * sizeof(float));
        for (int i = 0; i < N; i++) mono[T + i] = (st[i * 2] + st[i * 2 + 1]) * 0.5f;
        for (int i = 0; i < N / 3; i++) { float x = 0; for (int k = 0; k < T; k++) x += mono[i * 3 + k + 3] * fir[k]; pcm[i] = (short)lroundf(std::max(-1.f, std::min(1.f, x / sum)) * 32767); }
        if (recognizer_accept_waveform_s(r, pcm.data(), N / 3)) words(recognizer_result(r), res);
        char b[32];
        DWORD k;
        int l = snprintf(b, sizeof b, "%.4f\n", std::min(1.0, (double)at / std::max<int64_t>(total, 1)));
        if (so && so != INVALID_HANDLE_VALUE) WriteFile(so, b, l, &k, nullptr);
    }
    words(recognizer_final_result(r), res);
    return writeFile(utf8(out), res) ? 0 : 6;
}
