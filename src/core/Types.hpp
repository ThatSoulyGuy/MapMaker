#pragma once

#include <QVector2D>

struct Grid3i
{
    int x{0};
    int y{0};
    int z{0};
};

struct Vec3f
{
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

enum class ShapeType
{
    CUBE,
    SLOPE
};

enum class GameObjectType
{
    PLAYER_START,
    POINT_LIGHT,
    SPOT_LIGHT,
    SUN_LIGHT
};

enum class SlopeDirection
{
    POSITIVE_X,  // Slope rises toward +X
    NEGATIVE_X,  // Slope rises toward -X
    POSITIVE_Y,  // Slope rises toward +Y
    NEGATIVE_Y,  // Slope rises toward -Y
    POSITIVE_Z,  // Slope rises toward +Z
    NEGATIVE_Z   // Slope rises toward -Z
};

struct UvTransform
{
    QVector2D scale{1.0f, 1.0f};
    QVector2D offset{0.0f, 0.0f};
};
