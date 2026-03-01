#include "ui/Viewport.hpp"
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QCursor>
#include <QtMath>
#include <optional>
#include <limits>
#include <QGuiApplication>
#include <QStyleHints>
#include <QOpenGLShaderProgram>
#include <QBoxLayout>
#include <QPen>
#include <QPainter>
#include "rendering/Geometry.hpp"
#include "rendering/Mesh.hpp"
#include "rendering/MeshRenderable.hpp"
#include "rendering/Shader.hpp"
#include "baking/GreedyBaker.hpp"
#include "ecs/Components.hpp"
#include "core/GridConstants.hpp"
#include "ui/UvEditorDialog.hpp"
#include "baking/TextureUtils.hpp"
#include "rendering/AssimpLoader.hpp"

ViewportWidget::ViewportWidget(QWidget* parent) : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);

    BuildOverlayUi();

    connect(&frameTimer, &QTimer::timeout, this, &ViewportWidget::Tick);
    frameTimer.setInterval(16);
    frameTimer.setTimerType(Qt::PreciseTimer);
    frameTimer.start();
    elapsedTimer.start();
}

ViewportWidget::~ViewportWidget() {}

void ViewportWidget::BuildOverlayUi()
{
    toolBar = new QFrame(this);

    toolBar->setObjectName("ViewportToolBar");
    toolBar->setStyleSheet("#ViewportToolBar { background-color: rgba(25, 27, 32, 180); border-radius: 6px; }");

    auto* v = new QVBoxLayout(toolBar);

    v->setContentsMargins(6, 6, 6, 6);
    v->setSpacing(4);

    btnTranslate = new QToolButton(toolBar);
    btnTranslate->setText("Move");
    btnTranslate->setToolTip("Translate (W)");
    btnTranslate->setCheckable(true);

    btnScale = new QToolButton(toolBar);
    btnScale->setText("Scale");
    btnScale->setToolTip("Scale (R)");
    btnScale->setCheckable(true);

    btnUvEditor = new QToolButton(toolBar);
    btnUvEditor->setText("UVs");
    btnUvEditor->setToolTip("Open UV Editor (U)");

    v->addWidget(btnUvEditor);

    connect(btnUvEditor, &QToolButton::clicked, this, [this]{ OpenUvEditor(); });

    toolButtons = new QButtonGroup(toolBar);
    toolButtons->setExclusive(true);
    toolButtons->addButton(btnTranslate, 0);
    toolButtons->addButton(btnScale, 1);

    v->addWidget(btnTranslate);
    v->addWidget(btnScale);

    btnTranslate->setChecked(true);

    connect(toolButtons, &QButtonGroup::idToggled, this, [this](int id, bool on)
    {
        if (!on)
            return;

        currentTool = id == 0 ? Tool::TRANSLATE : Tool::SCALE;
        activeAxis = GizmoAxis::NONE;

        gizmoDragging = false;
        gizmoDirty = true;

        RebuildGizmoCpu();
        update();
    });

    speedPanel = new QFrame(this);

    speedPanel->setObjectName("ViewportSpeedPanel");
    speedPanel->setStyleSheet("#ViewportSpeedPanel { background-color: rgba(25, 27, 32, 180); border-radius: 6px; }");

    auto* h = new QHBoxLayout(speedPanel);

    h->setContentsMargins(8, 6, 8, 6);
    h->setSpacing(6);

    speedLabel = new QLabel("Speed", speedPanel);
    speedSlider = new QSlider(Qt::Horizontal, speedPanel);
    speedSlider->setMinimum(10);
    speedSlider->setMaximum(150);
    speedSlider->setValue(static_cast<int>(moveSpeed));
    speedSlider->setFixedWidth(160);
    speedValue = new QLabel(QString::number(static_cast<int>(moveSpeed)), speedPanel);

    h->addWidget(speedLabel);
    h->addWidget(speedSlider);
    h->addWidget(speedValue);

    connect(speedSlider, &QSlider::valueChanged, this, [this](int v)
    {
        moveSpeed = static_cast<float>(v);
        speedValue->setText(QString::number(v));
    });

    LayoutOverlayUi();
    toolBar->raise();
    speedPanel->raise();
}

void ViewportWidget::LayoutOverlayUi()
{
    const int margin = 8;

    if (toolBar)
    {
        toolBar->adjustSize();
        toolBar->move(margin, margin);
    }

    if (speedPanel)
    {
        speedPanel->adjustSize();

        const int x = width() - speedPanel->width() - margin;
        const int y = margin;

        speedPanel->move(x, y);
    }
}

void ViewportWidget::resizeEvent(QResizeEvent* event)
{
    QOpenGLWidget::resizeEvent(event);
    LayoutOverlayUi();
}

void ViewportWidget::resizeGL(int width, int height)
{
    const qreal dpr = devicePixelRatioF();

    const int fbw = std::max(1, static_cast<int>(std::lround(width * dpr)));
    const int fbh = std::max(1, static_cast<int>(std::lround(height * dpr)));

    glViewport(0, 0, fbw, fbh);

    viewportPixelWidth = fbw;
    viewportPixelHeight = fbh;

    camera.ResizeViewport(fbw, fbh);
}

static bool IsLightType(GameObjectType t)
{
    return t == GameObjectType::POINT_LIGHT ||
           t == GameObjectType::SPOT_LIGHT ||
           t == GameObjectType::SUN_LIGHT;
}

void ViewportWidget::paintGL()
{
    GLint vp[4]{0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);

    if (vp[2] != viewportPixelWidth || vp[3] != viewportPixelHeight)
    {
        viewportPixelWidth = vp[2];
        viewportPixelHeight = vp[3];

        camera.ResizeViewport(viewportPixelWidth, viewportPixelHeight);
    }

    if (hasPendingGeometryGroups && glReady)
    {
        BuildDrawGroupsFromGeometry(pendingGeometryGroups);

        hasPendingGeometryGroups = false;

        pendingGeometryGroups.clear();
    }

    UploadSelectionOutlineIfNeeded();
    UploadGizmoIfNeeded();

    glClearColor(0.08f, 0.09f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (gridAndAxes)
        gridAndAxes->RenderGrid(camera);

    if (!drawGroups.isEmpty())
    {
        lambertShader->bind();

        lambertShader->setUniformValue("uModel", QMatrix4x4());
        lambertShader->setUniformValue("uView", camera.GetViewMatrix());
        lambertShader->setUniformValue("uProj", camera.GetProjectionMatrix());
        lambertShader->setUniformValue("uTex", 0);

        glActiveTexture(GL_TEXTURE0);

        for (const auto& g : drawGroups)
        {
            GLuint tex = EnsureTextureForMaterial(g.materialId);
            glBindTexture(GL_TEXTURE_2D, tex);
            g.mesh->Draw();
        }

        glBindTexture(GL_TEXTURE_2D, 0);
        lambertShader->release();
    }


    // Imported mesh overlay (game objects + imported meshes)
    if (!importedMeshMap.isEmpty() && lambertShader)
    {
        const auto& reg = document->GetRegistry();

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);

        lambertShader->bind();
        lambertShader->setUniformValue("uView", camera.GetViewMatrix());
        lambertShader->setUniformValue("uProj", camera.GetProjectionMatrix());
        lambertShader->setUniformValue("uTex", 0);
        glActiveTexture(GL_TEXTURE0);

        // Extract camera right/up from view matrix for billboarding
        const QMatrix4x4 view = camera.GetViewMatrix();
        const QVector3D camRight(view(0,0), view(1,0), view(2,0));
        const QVector3D camUp(view(0,1), view(1,1), view(2,1));

        for (auto it = importedMeshMap.constBegin(); it != importedMeshMap.constEnd(); ++it)
        {
            ecs::Entity impEnt = reg.FindByUuid(it.key());
            if (impEnt == ecs::NullEntity) continue;

            const auto& gt = reg.Get<ecs::GridTransformComponent>(impEnt);
            const QVector3D entityPos(gt.origin.x * GRID_SIZE, gt.origin.y * GRID_SIZE, gt.origin.z * GRID_SIZE);

            QMatrix4x4 model;

            // Check if this is a billboard light icon
            bool isBillboard = false;
            if (reg.Has<ecs::GameObjectComponent>(impEnt))
                isBillboard = IsLightType(reg.Get<ecs::GameObjectComponent>(impEnt).type);

            if (isBillboard)
            {
                // Translate to entity center, then apply billboard rotation
                const QVector3D center = entityPos + QVector3D(gt.size.x * GRID_SIZE, gt.size.y * GRID_SIZE, gt.size.z * GRID_SIZE) * 0.5f;
                const QVector3D camFwd = QVector3D::crossProduct(camUp, camRight).normalized();

                // Build billboard matrix: columns are right, up, forward
                model(0,0) = camRight.x(); model(0,1) = camUp.x(); model(0,2) = camFwd.x(); model(0,3) = center.x();
                model(1,0) = camRight.y(); model(1,1) = camUp.y(); model(1,2) = camFwd.y(); model(1,3) = center.y();
                model(2,0) = camRight.z(); model(2,1) = camUp.z(); model(2,2) = camFwd.z(); model(2,3) = center.z();
                model(3,0) = 0;            model(3,1) = 0;         model(3,2) = 0;           model(3,3) = 1;
            }
            else
            {
                // Rotate around entity center
                const QVector3D halfSize(gt.size.x * GRID_SIZE * 0.5f, gt.size.y * GRID_SIZE * 0.5f, gt.size.z * GRID_SIZE * 0.5f);
                const QVector3D center = entityPos + halfSize;
                model.translate(center);
                model.rotate(gt.rotation.y, 0, 1, 0);
                model.rotate(gt.rotation.x, 1, 0, 0);
                model.rotate(gt.rotation.z, 0, 0, 1);
                model.translate(-halfSize);
            }

            lambertShader->setUniformValue("uModel", model);

            for (const auto& dg : it.value())
            {
                glBindTexture(GL_TEXTURE_2D, dg.texture);
                dg.mesh->Draw();
            }
        }

        glBindTexture(GL_TEXTURE_2D, 0);
        lambertShader->release();

        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
    }

    RenderGameObjectArrows();

    if (gridAndAxes)
        gridAndAxes->RenderAxes(camera);

    RenderGizmo();

    if (selectionOutline)
        selectionOutline->Render(camera);
}

void ViewportWidget::initializeGL()
{
    initializeOpenGLFunctions();
    glEnable(GL_DEPTH_TEST);

    lambertShader = CreateLambertShader();
    uvTestTexture = BuildUvTestTexture();
    currentTexture = uvTestTexture;

    const qreal dpr = devicePixelRatioF();

    const int fbw = std::max(1, static_cast<int>(std::lround(width() * dpr)));
    const int fbh = std::max(1, static_cast<int>(std::lround(height() * dpr)));

    glViewport(0, 0, fbw, fbh);
    viewportPixelWidth = fbw;
    viewportPixelHeight = fbh;

    camera.SetPerspective(60.0f, static_cast<float>(fbw) / static_cast<float>(fbh), 0.1f, 1000.0f);
    UpdateFlyCamera();

    scene = std::make_unique<Scene>();

    glReady = true;

    selectionOutline = std::make_unique<SelectionOutline>();
    selectionOutline->Initialize();

    gridAndAxes = std::make_unique<GridAndAxes>();
    gridAndAxes->Initialize();

    const int halfExtentCells = 100;
    const int majorEveryCells = 10;
    const float gridYOffset = -0.01f;
    const float axisLengthUnits = GRID_SIZE * static_cast<float>(halfExtentCells);

    gridAndAxes->Build(halfExtentCells, majorEveryCells, gridYOffset, axisLengthUnits);

    InitializeGizmoGl();

    UploadSelectionOutlineIfNeeded();
}

void ViewportWidget::SetDocument(MapDocument* doc)
{
    document = doc;

    if (document)
    {
        connect(document, &MapDocument::DocumentChanged, this, [this](){ RebuildFromDocument(); SyncGameObjectMeshes(); UpdateSelectionOutlineCPU(); RebuildGizmoCpu(); update(); });
        connect(document, &MapDocument::SelectionChanged, this, [this](){ UpdateSelectionOutlineCPU(); RebuildGizmoCpu(); update(); });

        connect(document, &MapDocument::MaterialChanged, this, [this](int matId, const TextureSettings& ts)
        {
            RefreshMaterialTexture(matId, ts);
            update();
        });

        RebuildFromDocument();
        UpdateSelectionOutlineCPU();
        RebuildGizmoCpu();
    }
}

GLuint ViewportWidget::BuildUvTestTextureWithParams(const TextureSettings& ts)
{
    QImage img = TextureUtils::MakeUvTestImage(8, 128);
    GLuint tex = 0;

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ts.wrapS);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ts.wrapT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ts.minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, ts.magFilter);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    return tex;
}

GLuint ViewportWidget::LoadTextureFromFileWithParams(const QString& path, const TextureSettings& ts)
{
    QImage img;

    if (!img.load(path))
        return 0;

    img = img.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);

    GLuint tex = 0;

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ts.wrapS);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ts.wrapT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ts.minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, ts.magFilter);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    return tex;
}

GLuint ViewportWidget::EnsureTextureForMaterial(int materialId)
{
    auto it = materialTextures.find(materialId);

    if (it != materialTextures.end())
        return it.value();

    const auto& ts = document->GetMaterialTextureSettings(materialId);
    GLuint tex = ts.useTestTexture ? BuildUvTestTextureWithParams(ts) : LoadTextureFromFileWithParams(ts.customPath, ts);

    materialTextures.insert(materialId, tex);
    return tex;
}

void ViewportWidget::RefreshMaterialTexture(int materialId, const TextureSettings& ts)
{
    if (!context() || !isValid())
        return;

    makeCurrent();

    auto it = materialTextures.find(materialId);

    if (it != materialTextures.end() && it.value() != 0)
    {
        GLuint old = it.value();
        glDeleteTextures(1, &old);
        materialTextures.remove(materialId);
    }

    GLuint tex = ts.useTestTexture ? BuildUvTestTextureWithParams(ts) : LoadTextureFromFileWithParams(ts.customPath, ts);

    materialTextures.insert(materialId, tex);

    doneCurrent();
}


void ViewportWidget::BuildDrawGroupsFromGeometry(const QVector<GeometryData>& groups)
{
    drawGroups.clear();

    // Build a material ID lookup from the registry (skip imported meshes)
    QVector<int> entityMaterialIds;
    if (document)
    {
        const auto& reg = document->GetRegistry();
        for (ecs::Entity e : reg.Alive())
        {
            if (reg.Has<ecs::ImportedMeshComponent>(e))
                continue;
            entityMaterialIds.push_back(reg.Get<ecs::MaterialRefComponent>(e).materialId);
        }
    }

    for (int i = 0; i < groups.size(); ++i)
    {
        const auto& g = groups[i];

        if (g.indices.isEmpty())
            continue;

        auto mesh = std::make_shared<Mesh>();

        mesh->Initialize(g);

        DrawGroup dg;

        dg.mesh = std::move(mesh);
        dg.materialId = (i < entityMaterialIds.size()) ? entityMaterialIds[i] : 0;

        drawGroups.push_back(std::move(dg));
    }

}

void ViewportWidget::RebuildFromDocument()
{
    if (!document) return;

    GreedyBaker baker;

    pendingGeometryGroups = baker.BakePerOwner(document->GetRegistry());
    hasPendingGeometryGroups = true;

    update();
}

void ViewportWidget::RebuildGizmoCpu()
{
    gizmoVerticesCPU.clear();
    gizmoVertexCount = 0;

    if (!document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    const auto& reg = document->GetRegistry();
    ecs::Entity e = reg.FindByUuid(sel);

    if (e == ecs::NullEntity)
        return;

    const auto& gt = reg.Get<ecs::GridTransformComponent>(e);
    const QVector3D minW = QVector3D(gt.origin.x * GRID_SIZE, gt.origin.y * GRID_SIZE, gt.origin.z * GRID_SIZE);
    const QVector3D sizeW = QVector3D(gt.size.x * GRID_SIZE, gt.size.y * GRID_SIZE, gt.size.z * GRID_SIZE);

    gizmoOriginWorld = minW + sizeW * 0.5f;

    const float distance = (camera.GetPosition() - gizmoOriginWorld).length();
    gizmoAxisLengthWorld = std::max(GRID_SIZE * 1.5f, distance * 0.15f);

    const QVector4D red(1.0f, 0.2f, 0.2f, 1.0f);
    const QVector4D green(0.2f, 1.0f, 0.2f, 1.0f);
    const QVector4D blue(0.2f, 0.5f, 1.0f, 1.0f);
    const QVector4D redHi(1.0f, 0.7f, 0.2f, 1.0f);
    const QVector4D greenHi(0.7f, 1.0f, 0.2f, 1.0f);
    const QVector4D blueHi(0.5f, 0.8f, 1.0f, 1.0f);

    auto push = [this](const QVector3D& p, const QVector4D& c)
    {
        gizmoVerticesCPU.push_back(p.x());
        gizmoVerticesCPU.push_back(p.y());
        gizmoVerticesCPU.push_back(p.z());
        gizmoVerticesCPU.push_back(c.x());
        gizmoVerticesCPU.push_back(c.y());
        gizmoVerticesCPU.push_back(c.z());
        gizmoVerticesCPU.push_back(c.w());

        gizmoVertexCount += 1;
    };

    auto addLine = [&](const QVector3D& a, const QVector3D& b, const QVector4D& c){ push(a, c); push(b, c); };

    auto addWireCube = [&](const QVector3D& center, float half, const QVector4D& col)
    {
        const QVector3D v000(center.x() - half, center.y() - half, center.z() - half);
        const QVector3D v001(center.x() - half, center.y() - half, center.z() + half);
        const QVector3D v010(center.x() - half, center.y() + half, center.z() - half);
        const QVector3D v011(center.x() - half, center.y() + half, center.z() + half);
        const QVector3D v100(center.x() + half, center.y() - half, center.z() - half);
        const QVector3D v101(center.x() + half, center.y() - half, center.z() + half);
        const QVector3D v110(center.x() + half, center.y() + half, center.z() - half);
        const QVector3D v111(center.x() + half, center.y() + half, center.z() + half);

        addLine(v000, v001, col);
        addLine(v001, v011, col);
        addLine(v011, v010, col);
        addLine(v010, v000, col);
        addLine(v100, v101, col);
        addLine(v101, v111, col);
        addLine(v111, v110, col);
        addLine(v110, v100, col);
        addLine(v000, v100, col);
        addLine(v001, v101, col);
        addLine(v010, v110, col);
        addLine(v011, v111, col);
    };

    const QVector3D xDir(1,0,0);
    const QVector3D yDir(0,1,0);
    const QVector3D zDir(0,0,1);

    const QVector3D xEnd = gizmoOriginWorld + xDir * gizmoAxisLengthWorld;
    const QVector3D yEnd = gizmoOriginWorld + yDir * gizmoAxisLengthWorld;
    const QVector3D zEnd = gizmoOriginWorld + zDir * gizmoAxisLengthWorld;

    const QVector4D cx = (activeAxis == GizmoAxis::X) ? redHi   : red;
    const QVector4D cy = (activeAxis == GizmoAxis::Y) ? greenHi : green;
    const QVector4D cz = (activeAxis == GizmoAxis::Z) ? blueHi  : blue;

    addLine(gizmoOriginWorld, xEnd, cx);
    addLine(gizmoOriginWorld, yEnd, cy);
    addLine(gizmoOriginWorld, zEnd, cz);

    if (currentTool == Tool::SCALE)
    {
        const float boxHalf = gizmoAxisLengthWorld * 0.08f;

        addWireCube(xEnd, boxHalf, cx);
        addWireCube(yEnd, boxHalf, cy);
        addWireCube(zEnd, boxHalf, cz);
    }

    gizmoDirty = true;
}

void ViewportWidget::UploadGizmoIfNeeded()
{
    if (!gizmoDirty || !gizmoVertexArrayObject.isCreated())
        return;

    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&gizmoVertexArrayObject);

    gizmoVertexBuffer.bind();
    gizmoVertexBuffer.allocate(gizmoVerticesCPU.constData(), gizmoVerticesCPU.size() * static_cast<int>(sizeof(float)));
    gizmoDirty = false;
}

void ViewportWidget::RenderGizmo()
{
    if (gizmoVertexCount <= 0)
        return;

    gizmoShader->bind();
    gizmoShader->setUniformValue("uView", camera.GetViewMatrix());
    gizmoShader->setUniformValue("uProj", camera.GetProjectionMatrix());

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&gizmoVertexArrayObject);
    glDrawArrays(GL_LINES, 0, gizmoVertexCount);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_LINES, 0, gizmoVertexCount);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);

    gizmoShader->release();
}

void ViewportWidget::UpdateSelectionOutlineCPU()
{
    outlineLinesCPU.clear();

    if (!document)
    {
        outlineDirty = true;
        RebuildGizmoCpu();

        return;
    }

    const QUuid id = document->GetSelection();

    if (id.isNull())
    {
        outlineDirty = true;
        RebuildGizmoCpu();

        return;
    }

    const auto& reg = document->GetRegistry();
    ecs::Entity ent = reg.FindByUuid(id);

    if (ent == ecs::NullEntity)
    {
        outlineDirty = true;
        RebuildGizmoCpu();

        return;
    }

    const auto& gt = reg.Get<ecs::GridTransformComponent>(ent);
    const QVector3D minW = QVector3D(gt.origin.x * GRID_SIZE, gt.origin.y * GRID_SIZE, gt.origin.z * GRID_SIZE);
    const QVector3D maxW = QVector3D((gt.origin.x + gt.size.x) * GRID_SIZE, (gt.origin.y + gt.size.y) * GRID_SIZE, (gt.origin.z + gt.size.z) * GRID_SIZE);

    const QVector3D v000 = { minW.x(), minW.y(), minW.z() };
    const QVector3D v001 = { minW.x(), minW.y(), maxW.z() };
    const QVector3D v010 = { minW.x(), maxW.y(), minW.z() };
    const QVector3D v011 = { minW.x(), maxW.y(), maxW.z() };
    const QVector3D v100 = { maxW.x(), minW.y(), minW.z() };
    const QVector3D v101 = { maxW.x(), minW.y(), maxW.z() };
    const QVector3D v110 = { maxW.x(), maxW.y(), minW.z() };
    const QVector3D v111 = { maxW.x(), maxW.y(), maxW.z() };

    auto add = [this](const QVector3D& a, const QVector3D& b){ outlineLinesCPU.push_back(a); outlineLinesCPU.push_back(b); };

    add(v000, v001);
    add(v001, v011);
    add(v011, v010);
    add(v010, v000);
    add(v100, v101);
    add(v101, v111);
    add(v111, v110);
    add(v110, v100);
    add(v000, v100);
    add(v001, v101);
    add(v010, v110);
    add(v011, v111);

    outlineDirty = true;

    RebuildGizmoCpu();
}

void ViewportWidget::InitializeGizmoGl()
{
    gizmoShader = std::make_unique<QOpenGLShaderProgram>();

    const char* vs =
        R"(
            #version 330 core
            layout(location=0) in vec3 aPosition;
            layout(location=1) in vec4 aColor;
            uniform mat4 uView;
            uniform mat4 uProj;
            out vec4 vColor;
            void main(){ vColor = aColor; gl_Position = uProj * uView * vec4(aPosition, 1.0); }
        )";

    const char* fs =
        R"(
            #version 330 core
            in vec4 vColor;
            out vec4 FragColor;
            void main(){ FragColor = vColor; }
        )";

    gizmoShader->addShaderFromSourceCode(QOpenGLShader::Vertex, vs);
    gizmoShader->addShaderFromSourceCode(QOpenGLShader::Fragment, fs);
    gizmoShader->link();

    gizmoVertexArrayObject.create();

    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&gizmoVertexArrayObject);

    gizmoVertexBuffer.create();
    gizmoVertexBuffer.bind();
    gizmoVertexBuffer.setUsagePattern(QOpenGLBuffer::DynamicDraw);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
}

void ViewportWidget::UploadSelectionOutlineIfNeeded()
{
    if (!outlineDirty || !selectionOutline)
        return;

    selectionOutline->SetLines(outlineLinesCPU);
    outlineDirty = false;
}

void ViewportWidget::mousePressEvent(QMouseEvent* event)
{
    lastMousePosition = event->pos();

    if (event->button() == Qt::RightButton)
    {
        EnableMouseLook();
        return;
    }

    if (event->button() == Qt::LeftButton)
    {
        if (document && !document->GetSelection().isNull())
        {
            GizmoAxis hit = PickGizmoAxisAt(event->pos());

            if (hit != GizmoAxis::NONE && (currentTool == Tool::TRANSLATE || currentTool == Tool::SCALE))
            {
                activeAxis = hit;
                gizmoDragging = true;

                {
                    const auto& reg = document->GetRegistry();
                    ecs::Entity dragE = reg.FindByUuid(document->GetSelection());
                    if (dragE != ecs::NullEntity)
                    {
                        const auto& gt = reg.Get<ecs::GridTransformComponent>(dragE);
                        dragStartOrigin = gt.origin;
                        dragStartSize = gt.size;
                    }
                }

                dragAnchorWorld = gizmoOriginWorld;

                const QVector3D dir = (hit == GizmoAxis::X) ? QVector3D(1,0,0) : (hit == GizmoAxis::Y ? QVector3D(0,1,0) : QVector3D(0,0,1));

                dragStartParam = AxisParamFromMouse(event->pos(), dragAnchorWorld, dir);
                update();
                return;
            }
        }

        leftButtonHeld = true;
        orbitDragging = false;

        pressPosition = event->pos();

        return;
    }
}

void ViewportWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (cameraMode == CameraMode::FLY && isMouseLookEnabled)
    {
        const QPoint center = rect().center();
        const QPoint delta = event->pos() - center;

        auto [deltaX, deltaY] = std::pair{delta.x(), delta.y()};

        if (deltaX != 0 || deltaY != 0)
        {
            flyYawDegrees -= static_cast<float>(deltaX) * mouseSensitivity;
            flyPitchDegrees -= static_cast<float>(deltaY) * mouseSensitivity;

            if (flyPitchDegrees > 89.0f)
                flyPitchDegrees = 89.0f;

            if (flyPitchDegrees < -89.0f)
                flyPitchDegrees = -89.0f;

            UpdateFlyCamera();

            QCursor::setPos(mapToGlobal(center));

            update();
        }

        return;
    }

    if (gizmoDragging && activeAxis != GizmoAxis::NONE && (currentTool == Tool::TRANSLATE || currentTool == Tool::SCALE))
    {
        const QVector3D dir = (activeAxis == GizmoAxis::X) ? QVector3D(1,0,0) : (activeAxis == GizmoAxis::Y ? QVector3D(0,1,0) : QVector3D(0,0,1));

        const float curParam   = AxisParamFromMouse(event->pos(), dragAnchorWorld, dir);
        const float deltaWorld = curParam - dragStartParam;
        const int deltaCells = static_cast<int>(std::lround(deltaWorld / GRID_SIZE));

        const QUuid sel = document ? document->GetSelection() : QUuid();

        if (!sel.isNull())
        {
            if (currentTool == Tool::TRANSLATE)
            {
                Vec3f o = dragStartOrigin;
                const float delta = static_cast<float>(deltaCells);

                if (activeAxis == GizmoAxis::X)
                    o.x = dragStartOrigin.x + delta;

                if (activeAxis == GizmoAxis::Y)
                    o.y = dragStartOrigin.y + delta;

                if (activeAxis == GizmoAxis::Z)
                    o.z = dragStartOrigin.z + delta;

                {
                    const auto& reg = document->GetRegistry();
                    ecs::Entity ent = reg.FindByUuid(sel);
                    if (ent != ecs::NullEntity && reg.Has<ecs::GridTransformComponent>(ent))
                    {
                        const auto& gt = reg.Get<ecs::GridTransformComponent>(ent);
                        if (o.x != gt.origin.x || o.y != gt.origin.y || o.z != gt.origin.z)
                        {
                            document->GetRegistry().Get<ecs::GridTransformComponent>(ent).origin = o;
                            document->NotifyChanged();
                        }
                    }
                }
            }
            else if (currentTool == Tool::SCALE)
            {
                Vec3f s = dragStartSize;
                const float delta = static_cast<float>(deltaCells);

                if (activeAxis == GizmoAxis::X)
                    s.x = std::max(0.01f, dragStartSize.x + delta);
                if (activeAxis == GizmoAxis::Y)
                    s.y = std::max(0.01f, dragStartSize.y + delta);
                if (activeAxis == GizmoAxis::Z)
                    s.z = std::max(0.01f, dragStartSize.z + delta);

                {
                    const auto& reg = document->GetRegistry();
                    ecs::Entity ent = reg.FindByUuid(sel);
                    if (ent != ecs::NullEntity && reg.Has<ecs::GridTransformComponent>(ent))
                    {
                        const auto& gt = reg.Get<ecs::GridTransformComponent>(ent);
                        if (s.x != gt.size.x || s.y != gt.size.y || s.z != gt.size.z)
                        {
                            document->GetRegistry().Get<ecs::GridTransformComponent>(ent).size = s;
                            document->NotifyChanged();
                        }
                    }
                }
            }
        }

        return;
    }
}

void ViewportWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        if (gizmoDragging)
        {
            gizmoDragging = false;
            activeAxis = GizmoAxis::NONE;
            update();

            return;
        }

        if (!orbitDragging)
        {
            if (auto hitId = PickAt(event->pos()))
                document->Select(*hitId);
            else
                document->Select(QUuid());
        }

        leftButtonHeld = false;
        orbitDragging = false;
    }
}

void ViewportWidget::keyPressEvent(QKeyEvent* event)
{
    if (event->isAutoRepeat())
        return;

    if (event->key() == Qt::Key_Escape)
    {
        DisableMouseLook();
        cameraMode = CameraMode::ORBIT;

        return;
    }

    if (cameraMode == CameraMode::FLY)
    {
        if (event->key() == Qt::Key_W)
            moveForwardPressed = true;

        if (event->key() == Qt::Key_S)
            moveBackwardPressed = true;

        if (event->key() == Qt::Key_A)
            moveLeftPressed = true;

        if (event->key() == Qt::Key_D)
            moveRightPressed = true;

        if (event->key() == Qt::Key_Space)
            moveUpPressed = true;

        if (event->key() == Qt::Key_Control)
            moveDownPressed = true;

        if (event->key() == Qt::Key_Shift)
            moveFastPressed = true;

        return;
    }

    if (event->key() == Qt::Key_W)
    {
        btnTranslate->setChecked(true);
        return;
    }

    if (event->key() == Qt::Key_R)
    {
        btnScale->setChecked(true);
        return;
    }

    if (event->key() == Qt::Key_U)
    {
        OpenUvEditor();

        return;
    }
}

void ViewportWidget::keyReleaseEvent(QKeyEvent* event)
{
    if (event->isAutoRepeat())
        return;

    if (cameraMode != CameraMode::FLY)
        return;

    if (event->key() == Qt::Key_W)
        moveForwardPressed = false;

    if (event->key() == Qt::Key_S)
        moveBackwardPressed = false;

    if (event->key() == Qt::Key_A)
        moveLeftPressed = false;

    if (event->key() == Qt::Key_D)
        moveRightPressed = false;

    if (event->key() == Qt::Key_Space)
        moveUpPressed = false;

    if (event->key() == Qt::Key_Control)
        moveDownPressed = false;

    if (event->key() == Qt::Key_Shift)
        moveFastPressed = false;
}


void ViewportWidget::focusOutEvent(QFocusEvent* event)
{
    Q_UNUSED(event);
    DisableMouseLook();
    cameraMode = CameraMode::ORBIT;
}

void ViewportWidget::EnableMouseLook()
{
    cameraMode = CameraMode::FLY;
    isMouseLookEnabled = true;

    flyCameraPosition = camera.GetPosition();

    const QVector3D direction = (camera.GetTarget() - camera.GetPosition()).normalized();

    flyYawDegrees = qRadiansToDegrees(std::atan2(direction.x(), direction.z()));
    flyPitchDegrees = qRadiansToDegrees(std::asin(std::clamp(direction.y(), -1.0f, 1.0f)));
    UpdateFlyCamera();

    setCursor(Qt::BlankCursor);
    setFocus(Qt::OtherFocusReason);

    QCursor::setPos(mapToGlobal(rect().center()));
}

void ViewportWidget::DisableMouseLook()
{
    if (!isMouseLookEnabled)
        return;

    isMouseLookEnabled = false;
    unsetCursor();

    moveForwardPressed = false;
    moveBackwardPressed = false;
    moveLeftPressed = false;
    moveRightPressed = false;
    moveUpPressed = false;
    moveDownPressed = false;
    moveFastPressed = false;
}

ViewportWidget::Ray ViewportWidget::BuildPickRay(const QPoint& position) const
{
    const qreal devicePixelRatio = devicePixelRatioF();
    const float mx = static_cast<float>(position.x()) * static_cast<float>(devicePixelRatio);
    const float my = static_cast<float>(position.y()) * static_cast<float>(devicePixelRatio);

    const float xNdc = (mx / static_cast<float>(viewportPixelWidth)) * 2.0f - 1.0f;
    const float yNdc = 1.0f - (my / static_cast<float>(viewportPixelHeight)) * 2.0f;

    const QMatrix4x4 view = camera.GetViewMatrix();
    const QMatrix4x4 proj = camera.GetProjectionMatrix();
    const QMatrix4x4 invViewProj = (proj * view).inverted();

    const QVector4D nearNdc(xNdc, yNdc, -1.0f, 1.0f);
    const QVector4D farNdc (xNdc, yNdc,  1.0f, 1.0f);

    QVector4D nearWorld = invViewProj * nearNdc;
    QVector4D farWorld  = invViewProj * farNdc;

    if (!qFuzzyIsNull(nearWorld.w()))
        nearWorld /= nearWorld.w();

    if (!qFuzzyIsNull(farWorld.w()))
        farWorld  /= farWorld.w();

    Ray ray;

    ray.origin = nearWorld.toVector3D();
    ray.direction = (farWorld.toVector3D() - ray.origin).normalized();

    return ray;
}

bool ViewportWidget::RayIntersectsAabb(const QVector3D& rayOrigin, const QVector3D& rayDirection, const QVector3D& boxMin, const QVector3D& boxMax, float& tHit)
{
    const float epsilon = 1e-8f;

    float tmin = 0.0f;
    float tmax = std::numeric_limits<float>::infinity();

    for (int axis = 0; axis < 3; ++axis)
    {
        const float origin = axis == 0 ? rayOrigin.x() : (axis == 1 ? rayOrigin.y() : rayOrigin.z());
        const float direction = axis == 0 ? rayDirection.x() : (axis == 1 ? rayDirection.y() : rayDirection.z());
        const float minv = axis == 0 ? boxMin.x() : (axis == 1 ? boxMin.y() : boxMin.z());
        const float maxv = axis == 0 ? boxMax.x() : (axis == 1 ? boxMax.y() : boxMax.z());

        if (std::fabs(direction) < epsilon)
        {
            if (origin < minv || origin > maxv)
                return false;
        }
        else
        {
            const float invD = 1.0f / direction;

            float t0 = (minv - origin) * invD;
            float t1 = (maxv - origin) * invD;

            if (t0 > t1)
                std::swap(t0, t1);

            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);

            if (tmax < tmin)
                return false;
        }
    }

    tHit = tmin;
    return tmax >= std::max(tmin, 0.0f);
}

std::optional<QUuid> ViewportWidget::PickAt(const QPoint& position) const
{
    if (!document)
        return std::nullopt;

    const Ray ray = BuildPickRay(position);

    float bestT = std::numeric_limits<float>::infinity();
    std::optional<QUuid> bestId = std::nullopt;

    const auto& reg = document->GetRegistry();
    for (ecs::Entity ent : reg.Alive())
    {
        if (!reg.Has<ecs::GridTransformComponent>(ent))
            continue;

        const auto& gt = reg.Get<ecs::GridTransformComponent>(ent);
        const QVector3D boxMin(gt.origin.x * GRID_SIZE, gt.origin.y * GRID_SIZE, gt.origin.z * GRID_SIZE);
        const QVector3D boxMax((gt.origin.x + gt.size.x) * GRID_SIZE, (gt.origin.y + gt.size.y) * GRID_SIZE, (gt.origin.z + gt.size.z) * GRID_SIZE);

        float tHit = 0.0f;

        if (RayIntersectsAabb(ray.origin, ray.direction, boxMin, boxMax, tHit))
        {
            if (tHit >= 0.0f && tHit < bestT)
            {
                bestT = tHit;
                bestId = reg.GetUuid(ent);
            }
        }
    }

    return bestId;
}


void ViewportWidget::Tick()
{
    const double elapsedNanoseconds = static_cast<double>(elapsedTimer.nsecsElapsed());
    elapsedTimer.restart();
    const float deltaTime = static_cast<float>(elapsedNanoseconds * 1.0e-9);

    if (cameraMode == CameraMode::FLY && isMouseLookEnabled)
    {
        const QVector3D forward = GetFlyForward();
        const QVector3D worldUp(0.0f, 1.0f, 0.0f);
        const QVector3D right = QVector3D::crossProduct(forward, worldUp).normalized();

        QVector3D moveDirection{0.0f, 0.0f, 0.0f};

        if (moveForwardPressed)
            moveDirection += forward;

        if (moveBackwardPressed)
            moveDirection -= forward;

        if (moveRightPressed)
            moveDirection += right;

        if (moveLeftPressed)
            moveDirection -= right;

        if (moveUpPressed)
            moveDirection += worldUp;

        if (moveDownPressed)
            moveDirection -= worldUp;

        if (!qFuzzyIsNull(moveDirection.lengthSquared()))
        {
            const float speed = moveSpeed * (moveFastPressed ? moveFastMultiplier : 1.0f);
            flyCameraPosition += moveDirection.normalized() * speed * deltaTime;
            UpdateFlyCamera();
        }
    }

    update();
}

void ViewportWidget::UpdateFlyCamera()
{
    const QVector3D forward = GetFlyForward();
    const QVector3D worldUp(0.0f, 1.0f, 0.0f);

    camera.SetLookAt(flyCameraPosition, flyCameraPosition + forward, worldUp);
}

QVector3D ViewportWidget::GetFlyForward() const
{
    const float yawRad = qDegreesToRadians(flyYawDegrees);
    const float pitchRad = qDegreesToRadians(flyPitchDegrees);
    const float cosPitch = std::cos(pitchRad);
    const float x = std::sin(yawRad) * cosPitch;
    const float y = std::sin(pitchRad);
    const float z = std::cos(yawRad) * cosPitch;

    return QVector3D(x, y, z).normalized();
}

QVector2D ViewportWidget::WorldToScreen(const QVector3D& p) const
{
    const QMatrix4x4 mvp = camera.GetProjectionMatrix() * camera.GetViewMatrix();

    QVector4D clip = mvp * QVector4D(p, 1.0f);

    if (std::abs(clip.w()) < 1e-6f)
        return QVector2D(std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::quiet_NaN());

    QVector3D ndc = QVector3D(clip.x(), clip.y(), clip.z()) / clip.w();

    const float xPx = (ndc.x() * 0.5f + 0.5f) * float(viewportPixelWidth);
    const float yPx = (1.0f - (ndc.y() * 0.5f + 0.5f)) * float(viewportPixelHeight);

    return QVector2D(xPx, yPx);
}

ViewportWidget::GizmoAxis ViewportWidget::PickGizmoAxisAt(const QPoint& mousePosPx) const
{
    if (document == nullptr || document->GetSelection().isNull())
        return GizmoAxis::NONE;

    const QVector3D o = gizmoOriginWorld;
    const float L = gizmoAxisLengthWorld;

    const QVector3D ends[3] =
    {
        o + QVector3D(1,0,0) * L,
        o + QVector3D(0,1,0) * L,
        o + QVector3D(0,0,1) * L
    };

    const QVector2D opx = WorldToScreen(o);
    const QVector2D ex = WorldToScreen(ends[0]);
    const QVector2D ey = WorldToScreen(ends[1]);
    const QVector2D ez = WorldToScreen(ends[2]);

    auto segDist = [](const QVector2D& p, const QVector2D& a, const QVector2D& b)
    {
        const QVector2D ab = b - a;
        const float len2 = QVector2D::dotProduct(ab, ab);

        if (len2 <= 1e-6f)
            return (p - a).length();

        float t = QVector2D::dotProduct(p - a, ab) / len2; t = std::clamp(t, 0.0f, 1.0f);

        const QVector2D proj = a + ab * t;

        return (p - proj).length();
    };

    const qreal dpr = devicePixelRatioF();
    const QVector2D mp(float(mousePosPx.x()) * float(dpr), float(mousePosPx.y()) * float(dpr));

    const float dx = segDist(mp, opx, ex);
    const float dy = segDist(mp, opx, ey);
    const float dz = segDist(mp, opx, ez);

    const float thresholdPx = 10.0f;
    float best = thresholdPx + 1.0f;

    GizmoAxis bestAxis = GizmoAxis::NONE;

    if (dx < best)
    {
        best = dx;
        bestAxis = GizmoAxis::X;
    }

    if (dy < best)
    {
        best = dy;
        bestAxis = GizmoAxis::Y;
    }

    if (dz < best)
    {
        best = dz;
        bestAxis = GizmoAxis::Z;
    }

    return bestAxis;
}

float ViewportWidget::AxisParamFromMouse(const QPoint& mousePosPx, const QVector3D& origin, const QVector3D& axisDir) const
{
    QVector3D v = axisDir.normalized();
    const QVector3D camFwd = (camera.GetTarget() - camera.GetPosition()).normalized();

    QVector3D n = QVector3D::crossProduct(v, QVector3D::crossProduct(camFwd, v));

    if (qFuzzyIsNull(n.lengthSquared()))
    {
        n = QVector3D::crossProduct(v, QVector3D(0,1,0));

        if (qFuzzyIsNull(n.lengthSquared()))
            n = QVector3D::crossProduct(v, QVector3D(1,0,0));
    }

    n.normalize();

    const Ray ray = BuildPickRay(mousePosPx);
    const float denom = QVector3D::dotProduct(ray.direction, n);

    if (std::abs(denom) < 1e-6f)
        return 0.0f;

    const float tRay = QVector3D::dotProduct(origin - ray.origin, n) / denom;
    const QVector3D hit = ray.origin + ray.direction * tRay;
    return QVector3D::dotProduct(hit - origin, v);
}

// MakeUvTestImage moved to baking/TextureUtils

GLuint ViewportWidget::BuildUvTestTexture()
{
    QImage img = TextureUtils::MakeUvTestImage(8, 128);

    GLuint tex = 0;

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
    glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);

    return tex;
}

void ViewportWidget::OpenUvEditor()
{
    if (!document)
        return;

    if (!uvEditor)
        uvEditor = std::make_unique<UvEditorDialog>(document, this);

    uvEditor->show();
    uvEditor->raise();
    uvEditor->activateWindow();
}

void ViewportWidget::SetImportedMesh(const QUuid& entityId, const QVector<ImportedMeshInput>& groups)
{
    makeCurrent();

    // Clean up old GL resources for this entity
    auto it = importedMeshMap.find(entityId);
    if (it != importedMeshMap.end())
    {
        for (auto& dg : it.value())
        {
            if (dg.texture)
                glDeleteTextures(1, &dg.texture);
        }
        importedMeshMap.erase(it);
    }

    QVector<ImportedDrawGroup> drawList;

    for (const auto& g : groups)
    {
        if (g.geometry.indices.isEmpty())
            continue;

        ImportedDrawGroup dg;

        dg.mesh = std::make_shared<Mesh>();
        dg.mesh->Initialize(g.geometry);

        if (g.texWidth > 0 && g.texHeight > 0 && !g.pixelData.isEmpty())
        {
            glGenTextures(1, &dg.texture);
            glBindTexture(GL_TEXTURE_2D, dg.texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(g.wrapS));
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(g.wrapT));
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(g.minFilter));
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(g.magFilter));
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                         static_cast<GLsizei>(g.texWidth),
                         static_cast<GLsizei>(g.texHeight),
                         0, GL_RGBA, GL_UNSIGNED_BYTE,
                         g.pixelData.constData());
            glGenerateMipmap(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        else
        {
            const unsigned char white[4] = {255, 255, 255, 255};
            glGenTextures(1, &dg.texture);
            glBindTexture(GL_TEXTURE_2D, dg.texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
            glBindTexture(GL_TEXTURE_2D, 0);
        }

        drawList.push_back(std::move(dg));
    }

    if (!drawList.isEmpty())
        importedMeshMap.insert(entityId, std::move(drawList));

    doneCurrent();
    update();
}

// Build a cross-shaped icon (two perpendicular quads) from a PNG image.
// The icon is GRID_SIZE units wide/tall, centered at origin.
// Build a single centered quad in XY plane for billboard rendering.
static ViewportWidget::ImportedMeshInput BuildIconQuadFromImage(const QImage& srcImg)
{
    ViewportWidget::ImportedMeshInput inp;

    const float h = GRID_SIZE * 0.5f; // half-extent

    // Single quad in XY plane, centered at origin — billboard rotation handles orientation
    auto base = static_cast<std::uint32_t>(inp.geometry.vertices.size());

    Vertex v0; v0.position = QVector3D(-h, -h, 0); v0.normal = QVector3D(0, 0, 1); v0.texcoord = QVector2D(0, 0);
    Vertex v1; v1.position = QVector3D( h, -h, 0); v1.normal = QVector3D(0, 0, 1); v1.texcoord = QVector2D(1, 0);
    Vertex v2; v2.position = QVector3D( h,  h, 0); v2.normal = QVector3D(0, 0, 1); v2.texcoord = QVector2D(1, 1);
    Vertex v3; v3.position = QVector3D(-h,  h, 0); v3.normal = QVector3D(0, 0, 1); v3.texcoord = QVector2D(0, 1);

    inp.geometry.vertices.push_back(v0);
    inp.geometry.vertices.push_back(v1);
    inp.geometry.vertices.push_back(v2);
    inp.geometry.vertices.push_back(v3);

    // Front face
    inp.geometry.indices.push_back(base);
    inp.geometry.indices.push_back(base + 1);
    inp.geometry.indices.push_back(base + 2);
    inp.geometry.indices.push_back(base);
    inp.geometry.indices.push_back(base + 2);
    inp.geometry.indices.push_back(base + 3);

    // Back face
    inp.geometry.indices.push_back(base + 2);
    inp.geometry.indices.push_back(base + 1);
    inp.geometry.indices.push_back(base);
    inp.geometry.indices.push_back(base + 3);
    inp.geometry.indices.push_back(base + 2);
    inp.geometry.indices.push_back(base);

    if (!srcImg.isNull())
    {
        QImage img = srcImg.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);
        inp.texWidth = static_cast<quint32>(img.width());
        inp.texHeight = static_cast<quint32>(img.height());
        inp.pixelData = QByteArray(reinterpret_cast<const char*>(img.constBits()),
                                   static_cast<int>(img.sizeInBytes()));
    }

    return inp;
}


void ViewportWidget::RenderGameObjectArrows()
{
    if (!document || !gizmoShader)
        return;

    const auto& reg = document->GetRegistry();

    // Build arrow line data for all game objects
    QVector<float> arrowVerts;
    GLsizei arrowVertCount = 0;

    auto pushVert = [&](const QVector3D& p, const QVector4D& c)
    {
        arrowVerts.push_back(p.x());
        arrowVerts.push_back(p.y());
        arrowVerts.push_back(p.z());
        arrowVerts.push_back(c.x());
        arrowVerts.push_back(c.y());
        arrowVerts.push_back(c.z());
        arrowVerts.push_back(c.w());
        ++arrowVertCount;
    };

    auto addLine = [&](const QVector3D& a, const QVector3D& b, const QVector4D& c)
    {
        pushVert(a, c);
        pushVert(b, c);
    };

    const QVector4D arrowColor(1.0f, 1.0f, 0.0f, 1.0f);

    for (ecs::Entity e : reg.Alive())
    {
        if (!reg.Has<ecs::GameObjectComponent>(e))
            continue;

        const auto& gt = reg.Get<ecs::GridTransformComponent>(e);
        const QVector3D entityPos(gt.origin.x * GRID_SIZE, gt.origin.y * GRID_SIZE, gt.origin.z * GRID_SIZE);
        const QVector3D halfSize(gt.size.x * GRID_SIZE * 0.5f, gt.size.y * GRID_SIZE * 0.5f, gt.size.z * GRID_SIZE * 0.5f);
        const QVector3D center = entityPos + halfSize;

        // Build rotation matrix from Euler angles (YXZ order)
        QMatrix4x4 rot;
        rot.rotate(gt.rotation.y, 0, 1, 0);
        rot.rotate(gt.rotation.x, 1, 0, 0);
        rot.rotate(gt.rotation.z, 0, 0, 1);

        // Forward direction is +Z in local space (matches fly camera convention)
        const QVector3D forward = rot.mapVector(QVector3D(0, 0, 1)).normalized();
        const QVector3D right = rot.mapVector(QVector3D(1, 0, 0)).normalized();
        const QVector3D up = rot.mapVector(QVector3D(0, 1, 0)).normalized();

        const float arrowLen = GRID_SIZE * 1.5f;
        const float headLen = arrowLen * 0.25f;

        const QVector3D tip = center + forward * arrowLen;

        // Shaft
        addLine(center, tip, arrowColor);

        // Arrowhead (two lines from tip back toward center, spread by right and up)
        const QVector3D headBack = -forward * headLen;
        addLine(tip, tip + headBack + right * headLen * 0.4f, arrowColor);
        addLine(tip, tip + headBack - right * headLen * 0.4f, arrowColor);
        addLine(tip, tip + headBack + up * headLen * 0.4f, arrowColor);
        addLine(tip, tip + headBack - up * headLen * 0.4f, arrowColor);
    }

    if (arrowVertCount == 0)
        return;

    // Render using gizmo shader and a temporary VBO
    gizmoShader->bind();
    gizmoShader->setUniformValue("uView", camera.GetViewMatrix());
    gizmoShader->setUniformValue("uProj", camera.GetProjectionMatrix());

    GLuint tmpVao, tmpVbo;
    glGenVertexArrays(1, &tmpVao);
    glGenBuffers(1, &tmpVbo);

    glBindVertexArray(tmpVao);
    glBindBuffer(GL_ARRAY_BUFFER, tmpVbo);
    glBufferData(GL_ARRAY_BUFFER, arrowVerts.size() * sizeof(float), arrowVerts.constData(), GL_STREAM_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));

    glLineWidth(2.0f);
    glDrawArrays(GL_LINES, 0, arrowVertCount);

    glBindVertexArray(0);
    glDeleteBuffers(1, &tmpVbo);
    glDeleteVertexArrays(1, &tmpVao);

    gizmoShader->release();
}

void ViewportWidget::LoadGameObjectModel(const QUuid& entityId, GameObjectType type)
{
    // FBX-based game objects
    if (type == GameObjectType::PLAYER_START)
    {
        const QString modelPath = QStringLiteral(ASSETS_DIR) + QStringLiteral("/BasedMan.fbx");

        LoadedModel loaded = LoadModelFromFile(modelPath);
        if (!loaded.valid) return;

        // Entity size in world units
        const float entityW = 1.0f * GRID_SIZE;
        const float entityH = 2.0f * GRID_SIZE;
        const float entityD = 1.0f * GRID_SIZE;

        // First pass: rotate all vertices -90° around X and compute new AABB
        // -90° around X: (x, y, z) → (x, z, -y)
        QVector3D newMin, newMax;
        bool first = true;

        for (auto& group : loaded.groups)
        {
            for (auto& v : group.geometry.vertices)
            {
                const float rx = v.position.x();
                const float ry = v.position.z();
                const float rz = -v.position.y();
                v.position = QVector3D(rx, ry, rz);

                const float rnx = v.normal.x();
                const float rny = v.normal.z();
                const float rnz = -v.normal.y();
                v.normal = QVector3D(rnx, rny, rnz);

                if (first) { newMin = newMax = v.position; first = false; }
                else
                {
                    newMin.setX(std::min(newMin.x(), rx));
                    newMin.setY(std::min(newMin.y(), ry));
                    newMin.setZ(std::min(newMin.z(), rz));
                    newMax.setX(std::max(newMax.x(), rx));
                    newMax.setY(std::max(newMax.y(), ry));
                    newMax.setZ(std::max(newMax.z(), rz));
                }
            }
        }

        // Scale to fit entity bounds, uniform scale to preserve proportions
        const QVector3D extent = newMax - newMin;
        const float scaleX = (extent.x() > 0.0001f) ? entityW / extent.x() : 1.0f;
        const float scaleY = (extent.y() > 0.0001f) ? entityH / extent.y() : 1.0f;
        const float scaleZ = (extent.z() > 0.0001f) ? entityD / extent.z() : 1.0f;
        const float uniformScale = std::min({scaleX, scaleY, scaleZ}) * 1.5f;

        // Center of model AABB after rotation
        const QVector3D modelCenter = (newMin + newMax) * 0.5f;
        // Target center: middle of entity bounds (entity goes from 0 to size)
        const QVector3D targetCenter(entityW * 0.5f, entityH * 0.5f, entityD * 0.5f);

        // Second pass: scale and center
        for (auto& group : loaded.groups)
        {
            for (auto& v : group.geometry.vertices)
                v.position = (v.position - modelCenter) * uniformScale + targetCenter;
        }

        QVector<ImportedMeshInput> inputs;
        for (const auto& group : loaded.groups)
        {
            ImportedMeshInput inp;
            inp.geometry = group.geometry;

            if (!group.baseColorTexture.isNull())
            {
                QImage img = group.baseColorTexture.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);
                inp.texWidth = static_cast<quint32>(img.width());
                inp.texHeight = static_cast<quint32>(img.height());
                inp.pixelData = QByteArray(reinterpret_cast<const char*>(img.constBits()),
                                           static_cast<int>(img.sizeInBytes()));
            }

            inputs.push_back(std::move(inp));
        }

        SetImportedMesh(entityId, inputs);
        return;
    }

    // Icon-based game objects (lights)
    QString iconPath;
    switch (type)
    {
    case GameObjectType::POINT_LIGHT: iconPath = QStringLiteral(ASSETS_DIR) + QStringLiteral("/light.png"); break;
    case GameObjectType::SPOT_LIGHT:  iconPath = QStringLiteral(ASSETS_DIR) + QStringLiteral("/spotlight.png"); break;
    case GameObjectType::SUN_LIGHT:   iconPath = QStringLiteral(ASSETS_DIR) + QStringLiteral("/sun.png"); break;
    default: return;
    }

    QImage iconImg;
    iconImg.load(iconPath);

    ImportedMeshInput inp = BuildIconQuadFromImage(iconImg);
    SetImportedMesh(entityId, { inp });
}

void ViewportWidget::SyncGameObjectMeshes()
{
    if (!document || !glReady) return;

    const auto& reg = document->GetRegistry();

    // Collect current game object entity IDs
    QSet<QUuid> goIds;
    for (ecs::Entity e : reg.Alive())
    {
        if (reg.Has<ecs::GameObjectComponent>(e))
            goIds.insert(reg.GetUuid(e));
    }

    // Remove meshes for deleted entities
    QList<QUuid> toRemove;
    for (auto it = importedMeshMap.constBegin(); it != importedMeshMap.constEnd(); ++it)
    {
        const QUuid& id = it.key();
        ecs::Entity e = reg.FindByUuid(id);
        if (e == ecs::NullEntity)
            toRemove.push_back(id);
    }

    if (!toRemove.isEmpty())
    {
        makeCurrent();
        for (const QUuid& id : toRemove)
        {
            auto it = importedMeshMap.find(id);
            if (it != importedMeshMap.end())
            {
                for (auto& dg : it.value())
                {
                    if (dg.texture)
                        glDeleteTextures(1, &dg.texture);
                }
                importedMeshMap.erase(it);
            }
        }
        doneCurrent();
    }

    // Load meshes for new game object entities
    for (const QUuid& id : goIds)
    {
        if (importedMeshMap.contains(id))
            continue;

        ecs::Entity e = reg.FindByUuid(id);
        if (e == ecs::NullEntity) continue;

        const auto& go = reg.Get<ecs::GameObjectComponent>(e);
        LoadGameObjectModel(id, go.type);
    }
}

GLuint ViewportWidget::LoadTextureFromFile(const QString& path)
{
    QImage img;

    if (!img.load(path))
        return 0;

    img = img.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);

    GLuint tex = 0;

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    return tex;
}
