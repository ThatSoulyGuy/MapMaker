#ifndef ECS_COMPONENTS_HPP
#define ECS_COMPONENTS_HPP

#include "core/Types.hpp"
#include <QString>

namespace ecs
{

struct NameComponent
{
    QString name;
};

struct GridTransformComponent
{
    Vec3f origin;
    Vec3f size;
    Vec3f rotation;  // Euler angles in degrees (pitch, yaw, roll)
};

struct ShapeComponent
{
    ShapeType shape{ShapeType::CUBE};
};

struct SlopeComponent
{
    SlopeDirection heightAxis{SlopeDirection::POSITIVE_Y};
    SlopeDirection sweepAxis{SlopeDirection::POSITIVE_Z};
    float heightStart{0.0f};
    float heightEnd{1.0f};
};

struct MaterialRefComponent
{
    int materialId{0};
};

struct UvComponent
{
    UvTransform uvX;
    UvTransform uvY;
    UvTransform uvZ;
};

struct ImportedMeshComponent {};

struct GameObjectComponent
{
    GameObjectType type{GameObjectType::PLAYER_START};
};

struct LightComponent
{
    float r{1.0f}, g{1.0f}, b{1.0f};
    float intensity{1.0f};
    float innerConeAngle{0.0f};
    float outerConeAngle{45.0f};
};

} // namespace ecs

#endif
