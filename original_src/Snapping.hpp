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

#endif
