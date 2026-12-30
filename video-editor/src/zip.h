// Small ZIP reader and writer (files up to 4 GB). Used for project packages and caption language packs.
#pragma once
#include <functional>
#include <string>
#include <vector>
using ZipProgress = std::function<bool(double)>;            // return false to stop
struct ZipItem { std::string name, path, data; };           // from a file (path), or from memory when path is empty
std::string zipWrite(const std::string &out, const std::vector<ZipItem> &items, const ZipProgress &p);   // "" = ok
std::string zipExtract(const std::string &zip, const std::string &dir, const ZipProgress &p);
