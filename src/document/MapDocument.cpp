#include "document/MapDocument.hpp"
#include <algorithm>

MapDocument::MapDocument(QObject* parent) : QObject(parent) {}

// ============================================================================
// Entity API
// ============================================================================

QUuid MapDocument::AddEntity(const Vec3f& origin, const Vec3f& size, const QString& name,
                             ShapeType shape, SlopeDirection slopeHeightAxis,
                             SlopeDirection slopeSweepAxis)
{
    QUuid uuid = QUuid::createUuid();
    ecs::Entity e = registry.Create(uuid);

    registry.Emplace<ecs::NameComponent>(e, ecs::NameComponent{ name });
    registry.Emplace<ecs::GridTransformComponent>(e, ecs::GridTransformComponent{ origin, size });
    registry.Emplace<ecs::ShapeComponent>(e, ecs::ShapeComponent{ shape });

    int matId = CreateMaterial();
    registry.Emplace<ecs::MaterialRefComponent>(e, ecs::MaterialRefComponent{ matId });
    registry.Emplace<ecs::UvComponent>(e);

    if (shape == ShapeType::SLOPE)
    {
        registry.Emplace<ecs::SlopeComponent>(e, ecs::SlopeComponent{
            slopeHeightAxis, slopeSweepAxis, 0.0f, size.y
        });
    }

    emit DocumentChanged();
    return uuid;
}

QUuid MapDocument::AddEntityFromSnapshot(const EntitySnapshot& snap)
{
    QUuid uuid = snap.id.isNull() ? QUuid::createUuid() : snap.id;
    ecs::Entity e = registry.Create(uuid);

    registry.Emplace<ecs::NameComponent>(e, ecs::NameComponent{ snap.name });
    registry.Emplace<ecs::GridTransformComponent>(e, ecs::GridTransformComponent{ snap.origin, snap.size, snap.rotation });

    if (snap.gameObjectType.has_value())
    {
        registry.Emplace<ecs::GameObjectComponent>(e, ecs::GameObjectComponent{ snap.gameObjectType.value() });
        registry.Emplace<ecs::ImportedMeshComponent>(e);

        const auto goType = snap.gameObjectType.value();
        if (goType == GameObjectType::POINT_LIGHT ||
            goType == GameObjectType::SPOT_LIGHT ||
            goType == GameObjectType::SUN_LIGHT)
        {
            registry.Emplace<ecs::LightComponent>(e, ecs::LightComponent{
                snap.lightR, snap.lightG, snap.lightB,
                snap.lightIntensity, snap.lightInnerCone, snap.lightOuterCone
            });
        }
    }
    else
    {
        registry.Emplace<ecs::ShapeComponent>(e, ecs::ShapeComponent{ snap.shape });

        int matId = (snap.materialId >= 0 && snap.materialId < materialStore.All().size())
            ? snap.materialId : CreateMaterial();
        registry.Emplace<ecs::MaterialRefComponent>(e, ecs::MaterialRefComponent{ matId });
        registry.Emplace<ecs::UvComponent>(e, ecs::UvComponent{ snap.uvX, snap.uvY, snap.uvZ });

        if (snap.shape == ShapeType::SLOPE)
        {
            registry.Emplace<ecs::SlopeComponent>(e, ecs::SlopeComponent{
                snap.slopeHeightAxis, snap.slopeSweepAxis, snap.slopeHeightStart, snap.slopeHeightEnd
            });
        }
    }

    emit DocumentChanged();
    return uuid;
}

void MapDocument::RemoveEntity(const QUuid& id)
{
    ecs::Entity e = registry.FindByUuid(id);
    if (e == ecs::NullEntity)
        return;

    registry.Destroy(e);

    if (selectedId == id)
    {
        selectedId = QUuid();
        emit SelectionChanged();
    }

    emit DocumentChanged();
}

void MapDocument::SetEntityUvX(const QUuid& id, const UvTransform& t)
{
    ecs::Entity e = registry.FindByUuid(id);
    if (e == ecs::NullEntity) return;

    registry.Get<ecs::UvComponent>(e).uvX = t;
    emit DocumentChanged();
}

void MapDocument::SetEntityUvY(const QUuid& id, const UvTransform& t)
{
    ecs::Entity e = registry.FindByUuid(id);
    if (e == ecs::NullEntity) return;

    registry.Get<ecs::UvComponent>(e).uvY = t;
    emit DocumentChanged();
}

void MapDocument::SetEntityUvZ(const QUuid& id, const UvTransform& t)
{
    ecs::Entity e = registry.FindByUuid(id);
    if (e == ecs::NullEntity) return;

    registry.Get<ecs::UvComponent>(e).uvZ = t;
    emit DocumentChanged();
}

EntitySnapshot MapDocument::TakeSnapshot(const QUuid& id) const
{
    EntitySnapshot snap;
    ecs::Entity e = registry.FindByUuid(id);
    if (e == ecs::NullEntity)
        return snap;

    snap.id = id;
    snap.name = registry.Get<ecs::NameComponent>(e).name;

    const auto& gt = registry.Get<ecs::GridTransformComponent>(e);
    snap.origin = gt.origin;
    snap.size = gt.size;
    snap.rotation = gt.rotation;

    if (registry.Has<ecs::GameObjectComponent>(e))
    {
        snap.gameObjectType = registry.Get<ecs::GameObjectComponent>(e).type;

        if (registry.Has<ecs::LightComponent>(e))
        {
            const auto& lc = registry.Get<ecs::LightComponent>(e);
            snap.lightR = lc.r;
            snap.lightG = lc.g;
            snap.lightB = lc.b;
            snap.lightIntensity = lc.intensity;
            snap.lightInnerCone = lc.innerConeAngle;
            snap.lightOuterCone = lc.outerConeAngle;
        }
    }
    else
    {
        if (registry.Has<ecs::ShapeComponent>(e))
            snap.shape = registry.Get<ecs::ShapeComponent>(e).shape;

        if (registry.Has<ecs::MaterialRefComponent>(e))
            snap.materialId = registry.Get<ecs::MaterialRefComponent>(e).materialId;

        if (registry.Has<ecs::UvComponent>(e))
        {
            const auto& uv = registry.Get<ecs::UvComponent>(e);
            snap.uvX = uv.uvX;
            snap.uvY = uv.uvY;
            snap.uvZ = uv.uvZ;
        }

        if (registry.Has<ecs::SlopeComponent>(e))
        {
            const auto& slope = registry.Get<ecs::SlopeComponent>(e);
            snap.slopeHeightAxis = slope.heightAxis;
            snap.slopeSweepAxis = slope.sweepAxis;
            snap.slopeHeightStart = slope.heightStart;
            snap.slopeHeightEnd = slope.heightEnd;
        }
    }

    return snap;
}

bool MapDocument::HasPlayerStart() const
{
    for (ecs::Entity e : registry.Alive())
    {
        if (registry.Has<ecs::GameObjectComponent>(e))
        {
            if (registry.Get<ecs::GameObjectComponent>(e).type == GameObjectType::PLAYER_START)
                return true;
        }
    }
    return false;
}

QVector<QUuid> MapDocument::GetAllEntityIds() const
{
    QVector<QUuid> ids;
    for (ecs::Entity e : registry.Alive())
        ids.push_back(registry.GetUuid(e));
    return ids;
}

// ============================================================================
// Notification
// ============================================================================

void MapDocument::NotifyChanged()
{
    emit DocumentChanged();
}

// ============================================================================
// Selection
// ============================================================================

void MapDocument::Select(const QUuid& id)
{
    selectedId = id;
    emit SelectionChanged();
}

void MapDocument::ClearAll()
{
    materialStore.Clear();
    registry.Clear();
    selectedId = QUuid();
    emit DocumentChanged();
    emit SelectionChanged();
}

// ============================================================================
// Material API
// ============================================================================

void MapDocument::SetTextureSettings(const TextureSettings& s)
{
    textureSettings = s;
    emit TextureSettingsChanged(textureSettings);
    emit DocumentChanged();
}

int MapDocument::CreateMaterial(const TextureSettings& init)
{
    int id = materialStore.Create(init);
    emit MaterialChanged(id, materialStore.Get(id));
    return id;
}

int MapDocument::CloneMaterial(int materialId)
{
    int id = materialStore.Clone(materialId);
    emit MaterialChanged(id, materialStore.Get(id));
    return id;
}

const TextureSettings& MapDocument::GetMaterialTextureSettings(int materialId) const
{
    return materialStore.Get(materialId);
}

void MapDocument::SetMaterialTextureSettings(int materialId, const TextureSettings& s)
{
    materialStore.Set(materialId, s);
    emit MaterialChanged(materialId, materialStore.Get(materialId));
    emit DocumentChanged();
}

const Material& MapDocument::GetMaterial(int materialId) const
{
    return materialStore.GetFull(materialId);
}

void MapDocument::SetMaterial(int materialId, const Material& m)
{
    materialStore.SetFull(materialId, m);
    emit MaterialChanged(materialId, materialStore.Get(materialId));
    emit DocumentChanged();
}

const QVector<Material>& MapDocument::GetMaterials() const
{
    return materialStore.All();
}
