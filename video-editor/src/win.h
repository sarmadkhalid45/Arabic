// Windows headers and small helpers.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <algorithm>
namespace Gdiplus { using std::max; using std::min; }
#include <gdiplus.h>
#include <string>

std::wstring wide(const std::string &s);
std::string utf8(const std::wstring &s);
std::string dataDir();                              // %LOCALAPPDATA%\FeatherCut, created on demand
std::string docsDir();                              // Documents\FeatherCut
void removeTree(const std::string &dir);            // only for folders this program just made
bool readFile(const std::string &path, std::string &out);
bool writeFile(const std::string &path, const std::string &data);   // via a temp file, never truncates on failure
bool renderTextGdi(const struct Clip &c, float px, float maxEm, float chars, struct Image &out);
bool savePng(const struct Image &im, const std::string &path);
double nowSec();
