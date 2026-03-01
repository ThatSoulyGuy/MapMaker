#ifndef MATERIALSTORE_HPP
#define MATERIALSTORE_HPP

#include <QString>
#include <QVector>
#include <cstdint>

// GL constant values (avoids pulling in OpenGL headers at the data layer)
namespace GlConst
{
    constexpr int REPEAT                = 0x2901;
    constexpr int CLAMP_TO_EDGE         = 0x812F;
    constexpr int NEAREST               = 0x2600;
    constexpr int LINEAR                = 0x2601;
    constexpr int LINEAR_MIPMAP_LINEAR  = 0x2703;
}

// Texture slot type tags for binary serialization
enum class TextureSlotType : uint32_t
{
    BASE_COLOR     = 0,
    NORMAL         = 1,
    ROUGHNESS      = 2,
    METALLIC       = 3,
    SPECULAR       = 4,
    DETAIL_ALBEDO  = 6,
    DETAIL_NORMAL  = 7,
    EMISSION       = 8,
    AO             = 9,
};

// Base-color texture (backward-compatible, has useTestTexture toggle)
struct TextureSettings
{
    bool useTestTexture{true};
    QString customPath;
    int wrapS{GlConst::REPEAT};
    int wrapT{GlConst::REPEAT};
    int minFilter{GlConst::LINEAR_MIPMAP_LINEAR};
    int magFilter{GlConst::LINEAR};
};

// Generic texture slot (path empty = not assigned)
struct TextureSlot
{
    QString path;
    int wrapS{GlConst::REPEAT};
    int wrapT{GlConst::REPEAT};
    int minFilter{GlConst::LINEAR_MIPMAP_LINEAR};
    int magFilter{GlConst::LINEAR};

    bool HasTexture() const { return !path.isEmpty(); }
};

struct Material
{
    int id{0};
    TextureSettings tex;                // base color / albedo

    TextureSlot normalMap;
    float normalStrength{1.0f};

    TextureSlot roughnessMap;
    float roughness{0.5f};

    TextureSlot metallicMap;
    float metallic{0.0f};

    TextureSlot specularMap;
    float specularStrength{0.5f};

    TextureSlot detailAlbedoMap;
    TextureSlot detailNormalMap;
    float detailScale{1.0f};

    TextureSlot emissionMap;
    float emissionStrength{1.0f};

    TextureSlot aoMap;
    float aoStrength{1.0f};
};

class MaterialStore
{
public:

    int Create(const TextureSettings& init = TextureSettings());
    int Clone(int materialId);

    // Base-color access (backward compat)
    const TextureSettings& Get(int materialId) const;
    void Set(int materialId, const TextureSettings& s);

    // Full material access
    const Material& GetFull(int materialId) const;
    void SetFull(int materialId, const Material& m);

    const QVector<Material>& All() const;
    void Clear();

private:

    QVector<Material> materials;
};

#endif
