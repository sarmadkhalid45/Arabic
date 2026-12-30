#include "record.h"
#include <cmath>
#include <cstring>
static const int N = 4800;              // 0.1 s per buffer, 2.4 s of slack for a busy computer

std::vector<std::string> Recorder::devices() {
    std::vector<std::string> o;
    for (UINT i = 0, n = waveInGetNumDevs(); i < n; i++) { WAVEINCAPSW c = {}; o.push_back(waveInGetDevCapsW(i, &c, sizeof c) == MMSYSERR_NOERROR ? utf8(c.szPname) : "?"); }
    return o;
}
static std::string header(int64_t samples) {
    std::string h(44, 0);
    auto p = [&](int at, uint32_t v, int n) { memcpy(&h[at], &v, n); };
    uint32_t b = (uint32_t)(samples * 2);
    memcpy(&h[0], "RIFF", 4); p(4, b + 36, 4); memcpy(&h[8], "WAVEfmt ", 8); p(16, 16, 4); p(20, 1, 2); p(22, 1, 2); p(24, 48000, 4); p(28, 96000, 4); p(32, 2, 2); p(34, 16, 2);
    memcpy(&h[36], "data", 4); p(40, b, 4);
    return h;
}
std::string Recorder::start(int dev, const std::string &f) {
    if (!waveInGetNumDevs()) return "No microphone was found. Plug one in and try again.";
    WAVEFORMATEX w = {WAVE_FORMAT_PCM, 1, 48000, 96000, 2, 16, 0};
    MMRESULT e = waveInOpen(&in, dev < 0 ? WAVE_MAPPER : (UINT)dev, &w, 0, 0, CALLBACK_NULL);
    if (e != MMSYSERR_NOERROR) { in = nullptr; return e == MMSYSERR_ALLOCATED ? "The microphone is in use by another program." : "The microphone could not be opened. On Windows 10 and 11, check Settings > Privacy > Microphone."; }
    path = f; written = 0; next = 0; level = 0; failed = false;
    file = CreateFileW(wide(f).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD k;
    std::string h = header(0);
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, h.data(), 44, &k, nullptr)) { waveInClose(in); in = nullptr; if (file != INVALID_HANDLE_VALUE) CloseHandle(file); return "The recording could not be saved. Is the disk full?"; }
    for (int i = 0; i < 24; i++) {
        buf[i].assign(N, 0);
        hd[i] = {};
        hd[i].lpData = (LPSTR)buf[i].data(); hd[i].dwBufferLength = N * 2;
        waveInPrepareHeader(in, &hd[i], sizeof hd[i]);
        waveInAddBuffer(in, &hd[i], sizeof hd[i]);
    }
    if (waveInStart(in) != MMSYSERR_NOERROR) { stop(); return "The microphone could not be started."; }
    return "";
}
void Recorder::store(WAVEHDR &h) {
    DWORD n = h.dwBytesRecorded, k = 0;
    if (!n || failed) return;
    const int16_t *s = (const int16_t *)h.lpData;
    int pk = 0;
    for (DWORD i = 0; i < n / 2; i++) pk = std::max(pk, abs((int)s[i]));
    level = std::max(pk / 32768.f, level * 0.6f);
    if (written * 2 + n > 0x7FFFF000ll || !WriteFile(file, s, n, &k, nullptr) || k != n) { failed = true; return; }     // 6 hours at most
    written += n / 2;
}
void Recorder::pump() {
    while (in && (hd[next].dwFlags & WHDR_DONE)) {
        store(hd[next]);
        hd[next].dwBytesRecorded = 0;
        hd[next].dwFlags &= ~WHDR_DONE;
        if (waveInAddBuffer(in, &hd[next], sizeof hd[next]) != MMSYSERR_NOERROR) { failed = true; return; }
        next = (next + 1) % 24;
    }
}
double Recorder::micPos() {
    MMTIME t = {};
    t.wType = TIME_SAMPLES;
    if (!in || waveInGetPosition(in, &t, sizeof t) != MMSYSERR_NOERROR) return seconds();
    return t.wType == TIME_SAMPLES ? t.u.sample / 48000.0 : t.wType == TIME_BYTES ? t.u.cb / 96000.0 : seconds();
}
bool Recorder::stop() {
    if (!in) return false;
    waveInReset(in);                    // hands back every buffer, the unfinished one included
    for (int i = 0; i < 24; i++) { WAVEHDR &h = hd[(next + i) % 24]; if (h.dwFlags & WHDR_DONE) store(h); }
    for (auto &h : hd) waveInUnprepareHeader(in, &h, sizeof h);
    waveInClose(in);
    in = nullptr;
    std::string h = header(written);
    DWORD k;
    SetFilePointer(file, 0, nullptr, FILE_BEGIN);
    WriteFile(file, h.data(), 44, &k, nullptr);
    CloseHandle(file);
    file = INVALID_HANDLE_VALUE;
    if (written < 4800) { DeleteFileW(wide(path).c_str()); return false; }
    return true;
}
