#ifndef UVTYPES_HPP
#define UVTYPES_HPP

#include <QtGlobal>
#include <array>

enum class CubeFace : int
{
    PosX = 0,
    NegX = 1,
    PosY = 2,
    NegY = 3,
    PosZ = 4,
    NegZ = 5,
    Count = 6
};

struct FaceUv
{
    float offsetU = 0.0f;
    float offsetV = 0.0f;
    float scaleU  = 1.0f;
    float scaleV  = 1.0f;
    float rotationDeg = 0.0f;
};

using FaceUvArray = std::array<FaceUv, static_cast<int>(CubeFace::Count)>;

#endif
