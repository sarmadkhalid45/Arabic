// Microphone recording, streamed straight to a WAV file.
#pragma once
#include "win.h"
#include <mmsystem.h>
#include <cstdint>
#include <vector>
class Recorder {
public:
    static std::vector<std::string> devices();
    std::string start(int device, const std::string &file);     // -1 = the Windows default; "" = ok
    void pump();                        // call often: stores finished buffers
    bool stop();                        // false when nothing usable was recorded
    bool on() const { return in != nullptr; }
    double seconds() const { return written / 48000.0; }
    double micPos();                    // seconds recorded so far, including buffers in flight
    float level = 0;
    bool failed = false;                // disk full or microphone unplugged
    std::string path;
private:
    void store(WAVEHDR &h);
    HWAVEIN in = nullptr;
    HANDLE file = INVALID_HANDLE_VALUE;
    int64_t written = 0;
    size_t next = 0;
    WAVEHDR hd[24];
    std::vector<int16_t> buf[24];
};
