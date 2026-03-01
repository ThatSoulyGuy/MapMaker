#ifndef MAPDOCUMENT_HPP
#define MAPDOCUMENT_HPP

#include <QOpenGLContext>
#include <QObject>
#include <QPointF>
#include <QUuid>
#include <QString>
#include <QVector>
#include <QVector2D>

struct Grid3i
{
    int x{0};
    int y{0};
    int z{0};
};

enum class ShapeType
{
    CUBE,
    SLOPE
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

struct Cube
{
    QUuid id;
    QString name;
    Grid3i origin;
    Grid3i size;
    int materialId{0};
    ShapeType shape{ShapeType::CUBE};
    SlopeDirection slopeDir{SlopeDirection::POSITIVE_Y};
    float slopeHeightStart{0.0f};  // Height at start edge (0 = bottom of bounding box)
    float slopeHeightEnd{1.0f};    // Height at end edge (in grid units, relative to origin.y)

    UvTransform uvX;
    UvTransform uvY;
    UvTransform uvZ;
};

struct TextureSettings
{
    bool useTestTexture{true};
    QString customPath;
    int wrapS{GL_REPEAT};
    int wrapT{GL_REPEAT};
    int minFilter{GL_LINEAR_MIPMAP_LINEAR};
    int magFilter{GL_LINEAR};
};

struct Material
{
    int id{0};
    TextureSettings tex;
};

class MapDocument : public QObject
{
    Q_OBJECT

public:

    int CreateMaterial(const TextureSettings& init = TextureSettings());
    int CloneMaterial(int materialId);
    const TextureSettings& GetMaterialTextureSettings(int materialId) const;
    void SetMaterialTextureSettings(int materialId, const TextureSettings& s);
    void SetCubeMaterial(const QUuid& id, int newMaterialId);

    const TextureSettings& GetTextureSettings() const { return textureSettings; }
    void SetTextureSettings(const TextureSettings& s);

    const QVector<Cube>& GetCubes() const { return cubes; }

    TextureSettings textureSettings;

    explicit MapDocument(QObject* parent = nullptr);

    const QUuid& GetSelection() const { return selectedId; }

    const Cube* FindCube(const QUuid& id) const;
    Cube* FindCube(const QUuid& id);

    Cube& AddCube(const Grid3i& origin, const Grid3i& size, const QString& name);
    Cube& AddSlope(const Grid3i& origin, const Grid3i& size, const QString& name, SlopeDirection dir);

    void RemoveCube(const QUuid& id);
    void Select(const QUuid& id);
    void Clear();
    void SetCubeName(const QUuid& id, const QString& name);
    void SetCubeOrigin(const QUuid& id, const Grid3i& origin);
    void SetCubeSize(const QUuid& id, const Grid3i& size);
    Cube& AddCubeWithId(const QUuid& id, const Grid3i& origin, const Grid3i& size, const QString& name, int materialId, ShapeType shape = ShapeType::CUBE, SlopeDirection slopeDir = SlopeDirection::POSITIVE_Y, float slopeHeightStart = 0.0f, float slopeHeightEnd = 1.0f);

    void SetCubeUvX(const QUuid& id, const UvTransform& t);
    void SetCubeUvY(const QUuid& id, const UvTransform& t);
    void SetCubeUvZ(const QUuid& id, const UvTransform& t);

    void SetSlopeDirection(const QUuid& id, SlopeDirection dir);
    void SetSlopeHeights(const QUuid& id, float startHeight, float endHeight);

    const QVector<Material>& GetMaterials() const;

    void ClearAll();

signals:

    void DocumentChanged();
    void SelectionChanged();
    void TextureSettingsChanged(const TextureSettings&);
    void MaterialChanged(int materialId, const TextureSettings& s);

private:

    QVector<Cube> cubes;
    QUuid selectedId;

    QVector<Material> materials;
};

#endif
