#pragma once
#include <string>

struct HsvRange
{
    int hLo = 100, hHi = 128;
    int sLo = 145, sHi = 255;
    int vLo = 105, vHi = 255;
};

bool saveRange(const std::string &path, const HsvRange &r);
bool loadRange(const std::string &path, HsvRange &r);