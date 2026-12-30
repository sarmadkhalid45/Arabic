// Built-in music and sound effects. Everything is synthesized here from code, so it is free to use anywhere.
#pragma once
#include <string>
#include <vector>
struct StockItem { const char *name, *mood; bool music; };
extern const StockItem kStock[];
extern const int kStockCount;
int stockIndex(const std::string &fileName);            // "Night Drive.wav" -> index, or -1
std::vector<float> makeStock(int index);                // 48 kHz stereo
std::string wavBytes(const std::vector<float> &stereo); // 16-bit WAV file
