// Offline speech recognition (Vosk). The engine runs in a second copy of this program, so that a crash or an
// unsupported processor can never take the open project down.
#pragma once
#include "model.h"
#include <functional>
struct SpeechModel { std::string name, dir; };
std::vector<SpeechModel> speechModels();            // language packs next to the program and those added by the user
std::string addSpeechModel(const std::string &zip, const std::function<bool(double)> &progress);    // "" = ok
struct Word { double s, e; std::string w; bool first; };    // first = begins a new sentence or phrase
std::string hearWords(const Project &p, const SpeechModel &m, std::vector<Word> &out, const std::function<bool(double)> &progress);
std::vector<Clip> captionLines(const std::vector<Word> &w, int maxChars, bool english);
int captionsCli(int argc, wchar_t **argv);          // the helper process: --captions project model-folder out.txt
