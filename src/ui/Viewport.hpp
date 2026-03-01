#ifndef VIEWPORT_HPP
#define VIEWPORT_HPP

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QPoint>
#include <QTimer>
#include <QElapsedTimer>
#include <QToolButton>
#include <QButtonGroup>
#include <QSlider>
#include <QLabel>
#include <QFrame>
#include <QResizeEvent>
#include <memory>
#include <QHash>
#include "rendering/Scene.hpp"
#include "rendering/Camera.hpp"
#include "rendering/Mesh.hpp"
#include "document/MapDocument.hpp"
#include "rendering/Geometry.hpp"
#include "rendering/SelectionOutline.hpp"
#include "rendering/GridAndAxes.hpp"

class UvEditorDialog;

class ViewportWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT

public:

    explicit ViewportWidget(QWidget* parent = nullptr);

    ~ViewportWidget() override;

    void SetDocument(MapDocument* doc);

protected:

    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;

    void resizeEvent(QResizeEvent* event) override;

    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:

    struct DrawGroup
    {
        std::shared_ptr<Mesh> mesh;
        int materialId{0};
    };

    enum class CameraMode
    {
        ORBIT,
        FLY
    };

    enum class Tool
    {
        TRANSLATE,
        SCALE
    };

    enum class GizmoAxis
    {
        NONE,
        X,
        Y,
        Z
    };

    struct Ray
    {
        QVector3D origin;
        QVector3D direction;
    };

    void RebuildFromDocument();

    void UpdateSelectionOutlineCPU();
    void UploadSelectionOutlineIfNeeded();

    void EnableMouseLook();
    void DisableMouseLook();
    void Tick();
    void UpdateFlyCamera();

    QVector3D GetFlyForward() const;

    std::optional<QUuid> PickAt(const QPoint& position) const;

    Ray BuildPickRay(const QPoint& position) const;

    static bool RayIntersectsAabb(const QVector3D& rayOrigin, const QVector3D& rayDirection, const QVector3D& boxMin, const QVector3D& boxMax, float& tHit);

    void BuildOverlayUi();
    void LayoutOverlayUi();

    void InitializeGizmoGl();
    void RebuildGizmoCpu();
    void UploadGizmoIfNeeded();
    void RenderGizmo();

    void BuildDrawGroupsFromGeometry(const QVector<GeometryData>&);

    GLuint BuildUvTestTextureWithParams(const TextureSettings& ts);
    GLuint LoadTextureFromFileWithParams(const QString& path, const TextureSettings& ts);
    GLuint EnsureTextureForMaterial(int materialId);
    void RefreshMaterialTexture(int materialId, const TextureSettings& ts);

    GizmoAxis PickGizmoAxisAt(const QPoint& mousePosPx) const;

    float AxisParamFromMouse(const QPoint& mousePosPx, const QVector3D& origin, const QVector3D& axisDir) const;

    QVector2D WorldToScreen(const QVector3D& p) const;

    GLuint BuildUvTestTexture();

    void OpenUvEditor();

    GLuint LoadTextureFromFile(const QString&);

    QVector<DrawGroup> drawGroups;
    QVector<GeometryData> pendingGeometryGroups;
    bool hasPendingGeometryGroups{false};

    QHash<int, GLuint> materialTextures;

    MapDocument* document{nullptr};
    std::unique_ptr<Scene> scene;

    GLuint uvTestTexture = 0;
    GLuint customTexture = 0;
    GLuint currentTexture = 0;

    Camera camera;

    std::shared_ptr<QOpenGLShaderProgram> lambertShader;

    bool leftButtonHeld{false};
    bool orbitDragging{false};

    QPoint pressPosition{0, 0};

    CameraMode cameraMode{CameraMode::ORBIT};

    bool isMouseLookEnabled{false};

    QVector3D flyCameraPosition{0.0f, 2.0f, 6.0f};

    float flyYawDegrees{0.0f};
    float flyPitchDegrees{0.0f};
    float mouseSensitivity{0.15f};
    float moveSpeed{20.0f};
    float moveFastMultiplier{3.0f};
    int viewportPixelWidth{0};
    int viewportPixelHeight{0};
    bool moveForwardPressed{false};
    bool moveBackwardPressed{false};
    bool moveLeftPressed{false};
    bool moveRightPressed{false};
    bool moveUpPressed{false};
    bool moveDownPressed{false};
    bool moveFastPressed{false};

    std::unique_ptr<SelectionOutline> selectionOutline;
    std::unique_ptr<GridAndAxes> gridAndAxes;

    QVector<QVector3D> outlineLinesCPU;
    bool outlineDirty{false};

    bool glReady{false};
    QTimer frameTimer;
    QElapsedTimer elapsedTimer;
    QPoint lastMousePosition{};

    QFrame* toolBar{nullptr};
    QButtonGroup* toolButtons{nullptr};

    QToolButton* btnTranslate{nullptr};
    QToolButton* btnScale{nullptr};

    QFrame* speedPanel{nullptr};
    QLabel* speedLabel{nullptr};
    QSlider* speedSlider{nullptr};
    QLabel* speedValue{nullptr};

    Tool currentTool{Tool::TRANSLATE};

    GizmoAxis activeAxis{GizmoAxis::NONE};

    bool gizmoDragging{false};

    Vec3f dragStartOrigin{0,0,0};
    Vec3f dragStartSize{1,1,1};

    float dragStartParam{0.0f};

    QVector3D gizmoOriginWorld{0,0,0};

    float gizmoAxisLengthWorld{1.0f};

    QVector3D dragAnchorWorld{0,0,0};

    std::unique_ptr<QOpenGLShaderProgram> gizmoShader;

    QOpenGLVertexArrayObject gizmoVertexArrayObject;
    QOpenGLBuffer gizmoVertexBuffer{QOpenGLBuffer::VertexBuffer};

    QVector<float> gizmoVerticesCPU;
    GLsizei gizmoVertexCount{0};

    QToolButton* btnUvEditor{nullptr};
    std::unique_ptr<UvEditorDialog> uvEditor;

    bool gizmoDirty{true};

    // --- Imported mesh overlay ---

    struct ImportedDrawGroup
    {
        std::shared_ptr<Mesh> mesh;
        GLuint texture{0};
    };

    QHash<QUuid, QVector<ImportedDrawGroup>> importedMeshMap;

    void LoadGameObjectModel(const QUuid& entityId, GameObjectType type);
    void SyncGameObjectMeshes();
    void RenderGameObjectArrows();

public:

    struct ImportedMeshInput
    {
        GeometryData geometry;
        quint32 texWidth{0};
        quint32 texHeight{0};
        quint32 wrapS{0x2901};
        quint32 wrapT{0x2901};
        quint32 minFilter{0x2703};
        quint32 magFilter{0x2601};
        QByteArray pixelData;
    };

    void SetImportedMesh(const QUuid& entityId, const QVector<ImportedMeshInput>& groups);
};

#endif
