#ifndef MAPDOCUMENT_HPP
#define MAPDOCUMENT_HPP

#include <QObject>
#include <QPointF>
#include <QUuid>
#include <QString>
#include <QVector>
#include <QVector2D>
#include <optional>
#include "core/Types.hpp"
#include "document/MaterialStore.hpp"
#include "ecs/Registry.hpp"
#include "ecs/Components.hpp"

struct EntitySnapshot
{
    QUuid id;
    QString name;
    Vec3f origin;
    Vec3f size;
    ShapeType shape{ShapeType::CUBE};
    SlopeDirection slopeHeightAxis{SlopeDirection::POSITIVE_Y};
    SlopeDirection slopeSweepAxis{SlopeDirection::POSITIVE_Z};
    float slopeHeightStart{0.0f};
    float slopeHeightEnd{1.0f};
    int materialId{0};
    UvTransform uvX;
    UvTransform uvY;
    UvTransform uvZ;
    Vec3f rotation;
    std::optional<GameObjectType> gameObjectType;
    // Light properties (only used when gameObjectType is a light type)
    float lightR{1.0f}, lightG{1.0f}, lightB{1.0f};
    float lightIntensity{1.0f};
    float lightInnerCone{0.0f};
    float lightOuterCone{45.0f};
};

class MapDocument : public QObject
{
    Q_OBJECT

public:

    explicit MapDocument(QObject* parent = nullptr);

    // --- Entity API ---

    QUuid AddEntity(const Vec3f& origin, const Vec3f& size, const QString& name,
                    ShapeType shape = ShapeType::CUBE,
                    SlopeDirection slopeHeightAxis = SlopeDirection::POSITIVE_Y,
                    SlopeDirection slopeSweepAxis = SlopeDirection::POSITIVE_Z);
    QUuid AddEntityFromSnapshot(const EntitySnapshot& snap);
    void  RemoveEntity(const QUuid& id);

    void SetEntityUvX(const QUuid& id, const UvTransform& t);
    void SetEntityUvY(const QUuid& id, const UvTransform& t);
    void SetEntityUvZ(const QUuid& id, const UvTransform& t);

    EntitySnapshot TakeSnapshot(const QUuid& id) const;
    QVector<QUuid> GetAllEntityIds() const;
    bool HasPlayerStart() const;

    ecs::Registry&       GetRegistry()       { return registry; }
    const ecs::Registry& GetRegistry() const { return registry; }

    // --- Notification ---

    void NotifyChanged();

    // --- Selection ---

    const QUuid& GetSelection() const { return selectedId; }
    void Select(const QUuid& id);
    void ClearAll();

    // --- Material API ---

    int CreateMaterial(const TextureSettings& init = TextureSettings());
    int CloneMaterial(int materialId);
    const TextureSettings& GetMaterialTextureSettings(int materialId) const;
    void SetMaterialTextureSettings(int materialId, const TextureSettings& s);

    const Material& GetMaterial(int materialId) const;
    void SetMaterial(int materialId, const Material& m);

    const TextureSettings& GetTextureSettings() const { return textureSettings; }
    void SetTextureSettings(const TextureSettings& s);
    const QVector<Material>& GetMaterials() const;

    MaterialStore& GetMaterialStore() { return materialStore; }
    const MaterialStore& GetMaterialStore() const { return materialStore; }

    TextureSettings textureSettings;

signals:

    void DocumentChanged();
    void SelectionChanged();
    void TextureSettingsChanged(const TextureSettings&);
    void MaterialChanged(int materialId, const TextureSettings& s);

private:

    QUuid selectedId;

    MaterialStore materialStore;
    ecs::Registry registry;
};

#endif
