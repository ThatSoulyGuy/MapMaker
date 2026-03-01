#ifndef SNAPPING_HPP
#define SNAPPING_HPP

#include <cmath>

inline int SnapCell(float valueCell)
{
    return static_cast<int>(std::llround(valueCell));
}

inline int ClampMin1(int v)
{
    return v < 1 ? 1 : v;
}

inline float ClampMinF(float v, float minVal = 0.01f)
{
    return v < minVal ? minVal : v;
}

#endif
