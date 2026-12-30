// Stock sounds and ZIP packages.  g++ -std=c++17 -O2 tests/parts_test.cpp src/music.cpp src/zip.cpp -lz && ./a.out <empty dir>
#include "../src/music.h"
#include "../src/zip.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
int main(int, char **v) {
    std::string d = v[1];
    auto yes = [](double) { return true; };
    for (int i = 0; i < kStockCount; i++) {
        auto t = std::chrono::steady_clock::now();
        auto s = makeStock(i);
        double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(), e = 0, l = 0, r = 0;
        float pk = 0; int quiet = 0, run = 0;
        for (size_t k = 0; k < s.size(); k++) { CHECK(std::isfinite(s[k])); pk = std::max(pk, fabsf(s[k])); e += s[k] * s[k]; (k & 1 ? r : l) += s[k] * s[k]; run = fabsf(s[k]) < 1e-4f ? run + 1 : 0; quiet = std::max(quiet, run); }
        double sec = s.size() / 96000.0, rms = sqrt(e / s.size());
        printf("%-13s %5.1fs peak %.2f rms %.3f balance %.2f  made in %.2fs\n", kStock[i].name, sec, pk, rms, l / (r + 1e-9), el);
        CHECK(pk > 0.3f && pk <= 0.9f); CHECK(rms > 0.03); CHECK(l / r > 0.5 && l / r < 2);
        if (kStock[i].music) { CHECK(sec > 45 && sec < 80); CHECK(quiet < 96000); }
        CHECK(fabsf(s.back()) < 0.02f);
        std::string w = wavBytes(s); CHECK(w.size() == 44 + s.size() * 2);
        std::ofstream(d + "/" + kStock[i].name + ".wav", std::ios::binary) << w;
        CHECK(stockIndex(std::string(kStock[i].name) + ".wav") == i);
    }
    std::string big(3000000, 0); for (size_t i = 0; i < big.size(); i++) big[i] = (char)(i * i >> 7);
    std::ofstream(d + "/big.bin", std::ios::binary) << big;
    CHECK(zipWrite(d + "/a.zip", {{"project.fcut", "", "hello"}, {"media/\xD9\x88 1.bin", d + "/big.bin", ""}, {"empty", "", ""}}, yes) == "");
    CHECK(system(("cd " + d + " && python3 -I -c \"import zipfile;z=zipfile.ZipFile('a.zip');assert z.testzip() is None;assert len(z.namelist())==3\"").c_str()) == 0);
    CHECK(zipExtract(d + "/a.zip", d + "/x", yes) == ""); CHECK(slurp(d + "/x/project.fcut") == "hello" && slurp(d + "/x/media/\xD9\x88 1.bin") == big);
    CHECK(system(("cd " + d + " && python3 -I -c \"import zipfile;z=zipfile.ZipFile('b.zip','w',zipfile.ZIP_DEFLATED);z.write('big.bin','m/big.bin');z.writestr('m/s','ab'*9999);z.close();z=zipfile.ZipFile('evil.zip','w');z.writestr('../evil.txt','x');z.close();z=zipfile.ZipFile('evil2.zip','w');z.writestr('C:/evil.txt','x')\"").c_str()) == 0);
    CHECK(zipExtract(d + "/b.zip", d + "/y", yes) == ""); CHECK(slurp(d + "/y/m/big.bin") == big && slurp(d + "/y/m/s").size() == 19998);
    CHECK(zipExtract(d + "/evil.zip", d + "/z", yes) != "" && slurp(d + "/evil.txt").empty()); CHECK(zipExtract(d + "/evil2.zip", d + "/z", yes) != "");
    std::string z = slurp(d + "/b.zip"); srand(3);
    for (int i = 0; i < 300; i++) { std::string q = z; for (int k = 0; k < 6; k++) q[k < 3 ? q.size() - 1 - rand() % 200 : rand() % q.size()] = (char)rand(); std::ofstream(d + "/q.zip", std::ios::binary) << q; zipExtract(d + "/q.zip", d + "/q", yes); }
    CHECK(zipWrite(d + "/c.zip", {{"b", d + "/big.bin", ""}}, [](double) { return false; }) == "Cancelled");
    puts("stock and zip tests passed");
}
