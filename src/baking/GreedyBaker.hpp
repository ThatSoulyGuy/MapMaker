#ifndef GREEDYBAKER_HPP
#define GREEDYBAKER_HPP

#include "rendering/Geometry.hpp"
#include "ecs/Registry.hpp"
#include "ecs/Components.hpp"
#include "core/Types.hpp"

struct BakeCube
{
    QUuid id;
    QString name;
    Vec3f origin;
    Vec3f size;
    int materialId{0};
    ShapeType shape{ShapeType::CUBE};
    SlopeDirection slopeHeightAxis{SlopeDirection::POSITIVE_Y};
    SlopeDirection slopeSweepAxis{SlopeDirection::POSITIVE_Z};
    float slopeHeightStart{0.0f};
    float slopeHeightEnd{1.0f};
    UvTransform uvX;
    UvTransform uvY;
    UvTransform uvZ;
};

class GreedyBaker
{

public:

    // 3D half-plane constraint: nx*x + ny*y + nz*z < d  (inside the volume)
    struct HalfPlane { float nx, ny, nz, d; };

    // Convex volume described by an AABB plus optional non-axis-aligned planes.
    struct EntityVolume
    {
        float aabbMin[3], aabbMax[3];
        QVector<HalfPlane> extraPlanes;
    };

    GeometryData Bake(const ecs::Registry& registry);
    QVector<GeometryData> BakePerOwner(const ecs::Registry& registry);

private:

    static QVector<BakeCube> BuildCubesFromRegistry(const ecs::Registry& registry);

    // Shape dispatch — only function that checks shape type
    static EntityVolume BuildEntityVolume(const BakeCube& cube);
};

#endif
