#include "document/MaterialStore.hpp"

namespace
{
    inline TextureSettings DefaultTex()
    {
        TextureSettings s;

        s.useTestTexture = true;
        s.customPath.clear();
        s.wrapS = GlConst::REPEAT;
        s.wrapT = GlConst::REPEAT;
        s.minFilter = GlConst::LINEAR_MIPMAP_LINEAR;
        s.magFilter = GlConst::LINEAR;

        return s;
    }
}

int MaterialStore::Create(const TextureSettings& init)
{
    Material m;
    m.id = materials.size();
    m.tex = init;
    materials.push_back(m);
    return m.id;
}

int MaterialStore::Clone(int materialId)
{
    if (materialId < 0 || materialId >= materials.size())
        return Create(DefaultTex());

    Material m = materials[materialId];
    m.id = materials.size();
    materials.push_back(m);
    return m.id;
}

const TextureSettings& MaterialStore::Get(int materialId) const
{
    static TextureSettings fallback = DefaultTex();
    if (materialId >= 0 && materialId < materials.size())
        return materials[materialId].tex;
    return fallback;
}

void MaterialStore::Set(int materialId, const TextureSettings& s)
{
    if (materialId < 0 || materialId >= materials.size())
        return;

    materials[materialId].tex = s;
}

const Material& MaterialStore::GetFull(int materialId) const
{
    static Material fallback;
    if (materialId >= 0 && materialId < materials.size())
        return materials[materialId];
    return fallback;
}

void MaterialStore::SetFull(int materialId, const Material& m)
{
    if (materialId < 0 || materialId >= materials.size())
        return;

    const int savedId = materials[materialId].id;
    materials[materialId] = m;
    materials[materialId].id = savedId;
}

const QVector<Material>& MaterialStore::All() const
{
    return materials;
}

void MaterialStore::Clear()
{
    materials.clear();
}
