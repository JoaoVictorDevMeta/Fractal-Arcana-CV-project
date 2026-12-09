#pragma once
#include <string>

struct HsvRange
{
    int hLo = 95, hHi = 135;
    int sLo = 80, sHi = 255;
    int vLo = 50, vHi = 255;
};

bool saveRange(const std::string &path, const HsvRange &r);
bool loadRange(const std::string &path, HsvRange &r);