#include "MapDocument.hpp"
#include <algorithm>
#include <QDebug>

namespace
{
    inline TextureSettings DefaultTex()
    {
        TextureSettings s;

        s.useTestTexture = true;
        s.customPath.clear();
        s.wrapS = GL_REPEAT;
        s.wrapT = GL_REPEAT;
        s.minFilter = GL_LINEAR_MIPMAP_LINEAR;
        s.magFilter = GL_LINEAR;

        return s;
    }
}

MapDocument::MapDocument(QObject* parent) : QObject(parent) {}

const Cube* MapDocument::FindCube(const QUuid& id) const
{
    for (const Cube& c : cubes)
    {
        if (c.id == id)
            return &c;
    }

    return nullptr;
}

Cube* MapDocument::FindCube(const QUuid& id)
{
    for (Cube& c : cubes)
    {
        if (c.id == id)
            return &c;
    }

    return nullptr;
}

Cube& MapDocument::AddCube(const Grid3i& origin, const Grid3i& size, const QString& name)
{
    Cube c;

    c.id = QUuid::createUuid();
    c.name = name;
    c.origin = origin;
    c.size = size;
    c.materialId = CreateMaterial(DefaultTex());
    c.shape = ShapeType::CUBE;

    cubes.push_back(c);

    emit DocumentChanged();
    return cubes.back();
}

Cube& MapDocument::AddSlope(const Grid3i& origin, const Grid3i& size, const QString& name, SlopeDirection dir)
{
    Cube c;

    c.id = QUuid::createUuid();
    c.name = name;
    c.origin = origin;
    c.size = size;
    c.materialId = CreateMaterial(DefaultTex());
    c.shape = ShapeType::SLOPE;
    c.slopeDir = dir;
    c.slopeHeightStart = 0.0f;
    c.slopeHeightEnd = static_cast<float>(size.y);

    cubes.push_back(c);

    emit DocumentChanged();
    return cubes.back();
}

Cube& MapDocument::AddCubeWithId(const QUuid& id, const Grid3i& origin, const Grid3i& size, const QString& name, int materialId, ShapeType shape, SlopeDirection slopeDir, float slopeHeightStart, float slopeHeightEnd)
{
    Cube c;

    c.id = id.isNull() ? QUuid::createUuid() : id;
    c.name = name;
    c.origin = origin;
    c.size = size;
    c.shape = shape;
    c.slopeDir = slopeDir;
    c.slopeHeightStart = slopeHeightStart;
    c.slopeHeightEnd = slopeHeightEnd;

    c.materialId = (materialId >= 0 && materialId < materials.size()) ? materialId : CreateMaterial(DefaultTex());

    cubes.push_back(c);

    emit DocumentChanged();
    return cubes.back();
}


void MapDocument::RemoveCube(const QUuid& id)
{
    cubes.erase(std::remove_if(cubes.begin(), cubes.end(), [&](const Cube& c){ return c.id == id; }), cubes.end());

    if (selectedId == id)
    {
        selectedId = QUuid();
        emit SelectionChanged();
    }

    emit DocumentChanged();
}

void MapDocument::Select(const QUuid& id)
{
    selectedId = id;

    emit SelectionChanged();
}

void MapDocument::Clear()
{
    cubes.clear();
    selectedId = QUuid();

    emit DocumentChanged();
    emit SelectionChanged();
}

void MapDocument::SetCubeName(const QUuid& id, const QString& name)
{
    if (Cube* c = FindCube(id))
    {
        c->name = name;
        emit DocumentChanged();
    }
}

void MapDocument::SetCubeOrigin(const QUuid& id, const Grid3i& origin)
{
    if (Cube* c = FindCube(id))
    {
        c->origin = origin;
        emit DocumentChanged();
    }
}

void MapDocument::SetCubeSize(const QUuid& id, const Grid3i& size)
{
    if (Cube* c = FindCube(id))
    {
        c->size = size;
        emit DocumentChanged();
    }
}

void MapDocument::SetCubeUvX(const QUuid& id, const UvTransform& t)
{
    if (Cube* c = FindCube(id))
    {
        c->uvX = t;
        qDebug() << "MapDocument::SetCubeUvX() - Updated cube UVX: scale=" << t.scale << "offset=" << t.offset;
        qDebug() << "  Emitting DocumentChanged signal";
        emit DocumentChanged();
    }
}
void MapDocument::SetCubeUvY(const QUuid& id, const UvTransform& t)
{
    if (Cube* c = FindCube(id))
    {
        c->uvY = t;
        emit DocumentChanged();
    }
}
void MapDocument::SetCubeUvZ(const QUuid& id, const UvTransform& t)
{
    if (Cube* c = FindCube(id))
    {
        c->uvZ = t;
        emit DocumentChanged();
    }
}

void MapDocument::SetTextureSettings(const TextureSettings& s)
{
    textureSettings = s;

    emit TextureSettingsChanged(textureSettings);
    emit DocumentChanged();
}

int MapDocument::CreateMaterial(const TextureSettings& init)
{
    Material m;
    m.id = materials.size();
    m.tex = init;
    materials.push_back(m);
    emit MaterialChanged(m.id, m.tex);
    return m.id;
}

int MapDocument::CloneMaterial(int materialId)
{
    if (materialId < 0 || materialId >= materials.size())
        return CreateMaterial(DefaultTex());

    Material m = materials[materialId];
    m.id = materials.size();
    materials.push_back(m);
    emit MaterialChanged(m.id, m.tex);
    return m.id;
}

const TextureSettings& MapDocument::GetMaterialTextureSettings(int materialId) const
{
    static TextureSettings fallback = DefaultTex();
    if (materialId >= 0 && materialId < materials.size())
        return materials[materialId].tex;
    return fallback;
}

void MapDocument::SetMaterialTextureSettings(int materialId, const TextureSettings& s)
{
    if (materialId < 0 || materialId >= materials.size())
        return;

    materials[materialId].tex = s;
    emit MaterialChanged(materialId, materials[materialId].tex);
    emit DocumentChanged();
}

void MapDocument::SetCubeMaterial(const QUuid& id, int newMaterialId)
{
    if (Cube* c = FindCube(id))
    {
        c->materialId = newMaterialId;
        emit DocumentChanged();
    }
}

const QVector<Material>& MapDocument::GetMaterials() const
{
    return materials;
}

void MapDocument::ClearAll()
{
    cubes.clear();
    materials.clear();
    selectedId = QUuid();
    emit DocumentChanged();
    emit SelectionChanged();
}

void MapDocument::SetSlopeDirection(const QUuid& id, SlopeDirection dir)
{
    if (Cube* c = FindCube(id))
    {
        if (c->shape == ShapeType::SLOPE)
        {
            c->slopeDir = dir;
            qDebug() << "MapDocument::SetSlopeDirection() - Updated slope direction to" << static_cast<int>(dir);
            emit DocumentChanged();
        }
    }
}

void MapDocument::SetSlopeHeights(const QUuid& id, float startHeight, float endHeight)
{
    if (Cube* c = FindCube(id))
    {
        if (c->shape == ShapeType::SLOPE)
        {
            c->slopeHeightStart = std::max(0.0f, std::min(startHeight, static_cast<float>(c->size.y)));
            c->slopeHeightEnd = std::max(0.0f, std::min(endHeight, static_cast<float>(c->size.y)));
            qDebug() << "MapDocument::SetSlopeHeights() - Updated heights to start=" << c->slopeHeightStart << "end=" << c->slopeHeightEnd;
            emit DocumentChanged();
        }
    }
}
