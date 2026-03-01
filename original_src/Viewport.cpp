#include "Viewport.hpp"
#include <QDebug>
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
#include "Geometry.hpp"
#include "Mesh.hpp"
#include "MeshRenderable.hpp"
#include "Shader.hpp"
#include "GreedyBaker.hpp"
#include "GridConstants.hpp"
#include "UvEditorDialog.hpp"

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

    btnRotate = new QToolButton(toolBar);
    btnRotate->setText("Rotate");
    btnRotate->setToolTip("Rotate (E)");
    btnRotate->setCheckable(true);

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
    toolButtons->addButton(btnRotate, 1);
    toolButtons->addButton(btnScale, 2);

    v->addWidget(btnTranslate);
    v->addWidget(btnRotate);
    v->addWidget(btnScale);

    btnTranslate->setChecked(true);

    connect(toolButtons, &QButtonGroup::idToggled, this, [this](int id, bool on)
    {
        if (!on)
            return;

        currentTool = id == 0 ? Tool::TRANSLATE : (id == 1 ? Tool::ROTATE : Tool::SCALE);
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

    if (hasPendingGeometry)
    {
        BuildSceneFromGeometry(pendingGeometry);
        hasPendingGeometry = false;
        pendingGeometry = GeometryData{};
    }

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
        connect(document, &MapDocument::DocumentChanged, this, [this](){ RebuildFromDocument(); UpdateSelectionOutlineCPU(); RebuildGizmoCpu(); update(); });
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
    QImage img = MakeUvTestImage(8, 128);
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

    img = img.convertToFormat(QImage::Format_RGBA8888).mirrored();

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
    qDebug() << "ViewportWidget::BuildDrawGroupsFromGeometry() - Building" << groups.size() << "draw groups";

    drawGroups.clear();

    const auto& cubes = document->GetCubes();

    for (int i = 0; i < groups.size(); ++i)
    {
        const auto& g = groups[i];

        if (g.indices.isEmpty())
            continue;

        auto mesh = std::make_shared<Mesh>();

        mesh->Initialize(g);

        qDebug() << "  Created mesh for group" << i << "with" << g.vertices.size() << "vertices";

        DrawGroup dg;

        dg.mesh = std::move(mesh);
        dg.materialId = (i < cubes.size()) ? cubes[i].materialId : 0;

        drawGroups.push_back(std::move(dg));
    }

    qDebug() << "  Total draw groups:" << drawGroups.size();
}

void ViewportWidget::RebuildFromDocument()
{
    if (!document) return;

    qDebug() << "ViewportWidget::RebuildFromDocument() - Rebuilding geometry from document";

    GreedyBaker baker;

    pendingGeometryGroups = baker.BakePerOwner(document->GetCubes());
    hasPendingGeometryGroups = true;

    qDebug() << "  Generated" << pendingGeometryGroups.size() << "geometry groups";

    update();
}


void ViewportWidget::BuildSceneFromGeometry(const GeometryData& geometry)
{
    auto mesh = std::make_shared<Mesh>();
    mesh->Initialize(geometry);

    auto renderable = std::make_unique<MeshRenderable>(mesh, lambertShader, QVector3D(0.85f, 0.85f, 0.95f));
    auto node = std::make_unique<SceneNode>();
    node->SetRenderable(std::move(renderable));

    scene = std::make_unique<Scene>();
    scene->GetRoot().AddChild(std::move(node));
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

    const Cube* c = document->FindCube(sel);

    if (!c)
        return;

    const QVector3D minW = QVector3D(static_cast<float>(c->origin.x) * GRID_SIZE, static_cast<float>(c->origin.y) * GRID_SIZE, static_cast<float>(c->origin.z) * GRID_SIZE);
    const QVector3D sizeW = QVector3D(static_cast<float>(c->size.x) * GRID_SIZE, static_cast<float>(c->size.y) * GRID_SIZE, static_cast<float>(c->size.z) * GRID_SIZE);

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

    if (currentTool == Tool::TRANSLATE || currentTool == Tool::SCALE)
    {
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
    }
    else
    {
        const int segments = 48;
        auto ring = [&](const QVector3D& nx, const QVector3D& ny, const QVector4D& col)
        {
            const float r = gizmoAxisLengthWorld;

            for (int i = 0; i < segments; ++i)
            {
                const float a0 = (2.0f * float(M_PI) * float(i)) / float(segments);
                const float a1 = (2.0f * float(M_PI) * float(i+1)) / float(segments);

                const QVector3D p0 = gizmoOriginWorld + nx * std::cos(a0) * r + ny * std::sin(a0) * r;
                const QVector3D p1 = gizmoOriginWorld + nx * std::cos(a1) * r + ny * std::sin(a1) * r;

                addLine(p0, p1, col);
            }
        };

        ring(QVector3D(0,1,0), QVector3D(0,0,1), red);
        ring(QVector3D(1,0,0), QVector3D(0,0,1), green);
        ring(QVector3D(1,0,0), QVector3D(0,1,0), blue);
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

    const Cube* c = document->FindCube(id);

    if (!c)
    {
        outlineDirty = true;
        RebuildGizmoCpu();

        return;
    }

    const QVector3D minW = QVector3D(static_cast<float>(c->origin.x) * GRID_SIZE, static_cast<float>(c->origin.y) * GRID_SIZE, static_cast<float>(c->origin.z) * GRID_SIZE);
    const QVector3D maxW = QVector3D(static_cast<float>(c->origin.x + c->size.x) * GRID_SIZE, static_cast<float>(c->origin.y + c->size.y) * GRID_SIZE, static_cast<float>(c->origin.z + c->size.z) * GRID_SIZE);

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

                if (const Cube* c = document->FindCube(document->GetSelection()))
                {
                    dragStartOrigin = c->origin;
                    dragStartSize = c->size;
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
                Grid3i o = dragStartOrigin;

                if (activeAxis == GizmoAxis::X)
                    o.x = dragStartOrigin.x + deltaCells;

                if (activeAxis == GizmoAxis::Y)
                    o.y = dragStartOrigin.y + deltaCells;

                if (activeAxis == GizmoAxis::Z)
                    o.z = dragStartOrigin.z + deltaCells;

                if (const Cube* c = document->FindCube(sel))
                {
                    if (o.x != c->origin.x || o.y != c->origin.y || o.z != c->origin.z)
                        document->SetCubeOrigin(sel, o);
                }
            }
            else if (currentTool == Tool::SCALE)
            {
                Grid3i s = dragStartSize;

                if (activeAxis == GizmoAxis::X)
                    s.x = std::max(1, dragStartSize.x + deltaCells);
                if (activeAxis == GizmoAxis::Y)
                    s.y = std::max(1, dragStartSize.y + deltaCells);
                if (activeAxis == GizmoAxis::Z)
                    s.z = std::max(1, dragStartSize.z + deltaCells);

                if (const Cube* c = document->FindCube(sel))
                {
                    if (s.x != c->size.x || s.y != c->size.y || s.z != c->size.z)
                        document->SetCubeSize(sel, s);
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

    if (event->key() == Qt::Key_E)
    {
        btnRotate->setChecked(true);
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

    for (const Cube& c : document->GetCubes())
    {
        const QVector3D boxMin(static_cast<float>(c.origin.x) * GRID_SIZE, static_cast<float>(c.origin.y) * GRID_SIZE, static_cast<float>(c.origin.z) * GRID_SIZE);
        const QVector3D boxMax(static_cast<float>(c.origin.x + c.size.x) * GRID_SIZE, static_cast<float>(c.origin.y + c.size.y) * GRID_SIZE, static_cast<float>(c.origin.z + c.size.z) * GRID_SIZE);

        float tHit = 0.0f;

        if (RayIntersectsAabb(ray.origin, ray.direction, boxMin, boxMax, tHit))
        {
            if (tHit >= 0.0f && tHit < bestT)
            {
                bestT = tHit;
                bestId = c.id;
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
    if (currentTool == Tool::ROTATE)
        return GizmoAxis::NONE;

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

QImage ViewportWidget::MakeUvTestImage(int tiles, int tileSize)
{
    const int W = tiles*tileSize, H = tiles * tileSize;

    QImage img(W, H, QImage::Format_RGBA8888);

    img.fill(QColor(220,220,220));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont f = p.font(); f.setPointSize(std::max(10, tileSize/5)); p.setFont(f);

    for (int v = 0; v < tiles; ++v)
    {
        for (int u = 0; u < tiles; ++u)
        {
            const QRect r(u*tileSize, v*tileSize, tileSize, tileSize);

            QColor a = ((u+v)&1) ? QColor(200, 200, 200) : QColor(180, 180, 180);

            p.fillRect(r, a);

            p.setPen(QPen(QColor(60, 60, 60), 2));
            p.drawRect(r.adjusted(1, 1, -1, -1));

            p.setPen(Qt::black);
            p.drawText(r.adjusted(4,4,-4,-4), Qt::AlignLeft|Qt::AlignTop, QString("U%1 V%2").arg(u).arg(v));
        }
    }

    p.end();

    return img.mirrored();
}

GLuint ViewportWidget::BuildUvTestTexture()
{
    QImage img = MakeUvTestImage(8, 128);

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

GLuint ViewportWidget::LoadTextureFromFile(const QString& path)
{
    QImage img;

    if (!img.load(path))
        return 0;

    img = img.convertToFormat(QImage::Format_RGBA8888).mirrored();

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
