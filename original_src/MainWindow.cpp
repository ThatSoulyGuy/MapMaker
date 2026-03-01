#include "MainWindow.hpp"
#include "EditorActions.hpp"
#include "Viewport.hpp"
#include "GreedyBaker.hpp"
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QAbstractButton>
#include "ui_mainwindow.h"

namespace
{
    static QJsonObject SerializeUv(const UvTransform& t)
    {
        QJsonObject o;

        o["scale"] = QJsonArray{ t.scale.x(),  t.scale.y() };
        o["offset"] = QJsonArray{ t.offset.x(), t.offset.y() };

        return o;
    }

    static UvTransform DeserializeUv(const QJsonObject& o)
    {
        UvTransform t;

        const QJsonArray sc = o.value("scale").toArray();
        const QJsonArray of = o.value("offset").toArray();

        if (sc.size() == 2)
            t.scale = QVector2D(float(sc.at(0).toDouble(1.0)), float(sc.at(1).toDouble(1.0)));

        if (of.size() == 2)
            t.offset = QVector2D(float(of.at(0).toDouble(0.0)), float(of.at(1).toDouble(0.0)));

        return t;
    }

    static QString CopyTextureIntoExportFolder(const QString& srcPath, const QString& exportDir, int materialId)
    {
        if (srcPath.isEmpty())
            return QString();

        QFileInfo srcInfo(srcPath);

        if (!srcInfo.exists() || !srcInfo.isFile())
            return QString();

        const QString ext = srcInfo.suffix().isEmpty() ? QStringLiteral("png") : srcInfo.suffix();

        const QString destName = QStringLiteral("mat_%1.%2").arg(materialId).arg(ext);
        const QString destPath = QDir(exportDir).filePath(destName);

        if (QFileInfo(destPath).absoluteFilePath() != srcInfo.absoluteFilePath())
        {
            if (QFileInfo::exists(destPath))
                QFile::remove(destPath);

            QFile::copy(srcInfo.absoluteFilePath(), destPath);
        }

        return destName;
    }

    static QJsonObject SerializeTextureSettingsForExport(const TextureSettings& ts, const QString& exportDir, int materialId)
    {
        QJsonObject o;
        o["useTestTexture"] = ts.useTestTexture;

        QString relFile;
        if (!ts.useTestTexture && !ts.customPath.isEmpty())
            relFile = CopyTextureIntoExportFolder(ts.customPath, exportDir, materialId);

        o["file"] = relFile;
        o["wrapS"] = ts.wrapS;
        o["wrapT"] = ts.wrapT;
        o["minFilter"] = ts.minFilter;
        o["magFilter"] = ts.magFilter;

        return o;
    }

    static TextureSettings DeserializeTextureSettings(const QJsonObject& o, const QString& mapDir)
    {
        TextureSettings ts{};
        ts.useTestTexture = o.value("useTestTexture").toBool(true);

        const QString rel = o.value("file").toString();

        ts.customPath = (ts.useTestTexture || rel.isEmpty()) ? QString() : QDir(mapDir).filePath(rel);

        ts.wrapS = o.value("wrapS").toInt(ts.wrapS);
        ts.wrapT = o.value("wrapT").toInt(ts.wrapT);
        ts.minFilter = o.value("minFilter").toInt(ts.minFilter);
        ts.magFilter = o.value("magFilter").toInt(ts.magFilter);

        return ts;
    }

    QString SaveAuthoringJson(const MapDocument& doc, const QString& path)
    {
        QJsonObject root;
        root["formatVersion"] = 2;

        const QString exportDir = QFileInfo(path).absolutePath();

        QJsonArray jCubes;

        for (const Cube& c : doc.GetCubes())
        {
            QJsonObject jc;
            jc["id"] = c.id.toString();
            jc["name"] = c.name;
            jc["origin"] = QJsonArray{ c.origin.x, c.origin.y, c.origin.z };
            jc["size"] = QJsonArray{ c.size.x,   c.size.y,   c.size.z   };
            jc["materialId"] = c.materialId;
            jc["shape"] = (c.shape == ShapeType::CUBE) ? "cube" : "slope";
            jc["slopeDir"] = static_cast<int>(c.slopeDir);
            jc["slopeHeightStart"] = c.slopeHeightStart;
            jc["slopeHeightEnd"] = c.slopeHeightEnd;

            jc["uvX"] = SerializeUv(c.uvX);
            jc["uvY"] = SerializeUv(c.uvY);
            jc["uvZ"] = SerializeUv(c.uvZ);

            jCubes.push_back(jc);
        }

        root["cubes"] = jCubes;

        QJsonArray jMaterials;

        for (const auto& m : doc.GetMaterials())
        {
            QJsonObject jm;

            jm["id"]  = m.id;
            jm["tex"] = SerializeTextureSettingsForExport(m.tex, exportDir, m.id);
            jMaterials.push_back(jm);
        }

        root["materials"] = jMaterials;

        QFile f(path);

        if (f.open(QIODevice::WriteOnly))
        {
            f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
            f.close();
        }

        return path;
    }

    struct LoadedMap
    {
        struct LoadedMaterial { int id{0}; TextureSettings tex{}; };
        QVector<LoadedMaterial> materials;
        QVector<Cube>           cubes;
    };

    static LoadedMap LoadAuthoringJsonFull(const QString& path)
    {
        LoadedMap out;

        QFile f(path);

        if (!f.open(QIODevice::ReadOnly))
            return out;

        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());

        f.close();
        if (!doc.isObject())
            return out;

        const QJsonObject root = doc.object();
        const QString mapDir = QFileInfo(path).absolutePath();

        for (const QJsonValue& mv : root.value("materials").toArray())
        {
            const QJsonObject jm = mv.toObject();

            LoadedMap::LoadedMaterial lm;

            lm.id = jm.value("id").toInt(0);
            lm.tex = DeserializeTextureSettings(jm.value("tex").toObject(), mapDir);
            out.materials.push_back(std::move(lm));
        }

        int unnamedIndex = 0;

        for (const QJsonValue& v : root.value("cubes").toArray())
        {
            const QJsonObject jc = v.toObject();
            Cube c;

            c.id = QUuid(jc.value("id").toString());
            if (c.id.isNull()) c.id = QUuid::createUuid();

            c.name = jc.value("name").toString(QString("Cube %1").arg(unnamedIndex++));

            const QJsonArray org = jc.value("origin").toArray();
            const QJsonArray siz = jc.value("size").toArray();

            c.origin = Grid3i{ org[0].toInt(), org[1].toInt(), org[2].toInt() };
            c.size = Grid3i{ std::max(1, siz[0].toInt()), std::max(1, siz[1].toInt()), std::max(1, siz[2].toInt()) };

            c.materialId = jc.value("materialId").toInt(0);

            const QString shapeStr = jc.value("shape").toString("cube");
            c.shape = (shapeStr == "slope") ? ShapeType::SLOPE : ShapeType::CUBE;
            c.slopeDir = static_cast<SlopeDirection>(jc.value("slopeDir").toInt(0));
            c.slopeHeightStart = jc.value("slopeHeightStart").toInt(0);
            c.slopeHeightEnd = jc.value("slopeHeightEnd").toInt(c.size.y);

            c.uvX = DeserializeUv(jc.value("uvX").toObject());
            c.uvY = DeserializeUv(jc.value("uvY").toObject());
            c.uvZ = DeserializeUv(jc.value("uvZ").toObject());

            out.cubes.push_back(c);
        }

        return out;
    }

    static QVector<Cube> LoadAuthoringJsonToCubes(const QString& path)
    {
        QVector<Cube> cubes;
        QFile f(path);

        if (!f.open(QIODevice::ReadOnly))
            return cubes;

        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());

        f.close();

        if (!doc.isObject())
            return cubes;

        const QJsonObject root = doc.object();
        const QJsonArray arr = root.value("cubes").toArray();

        cubes.reserve(arr.size());

        int unnamedIndex = 0;

        for (const QJsonValue& v : arr)
        {
            const QJsonObject jc = v.toObject();

            Cube c;

            c.id = QUuid(jc.value("id").toString());

            if (c.id.isNull())
                c.id = QUuid::createUuid();

            c.name = jc.value("name").toString(QString("Cube %1").arg(unnamedIndex++));

            const QJsonArray org = jc.value("origin").toArray();
            const QJsonArray siz = jc.value("size").toArray();

            c.origin = Grid3i{ org.at(0).toInt(), org.at(1).toInt(), org.at(2).toInt() };
            c.size = Grid3i{ std::max(1, siz.at(0).toInt()), std::max(1, siz.at(1).toInt()), std::max(1, siz.at(2).toInt()) };

            c.materialId = jc.value("materialId").toInt(0);

            const QString shapeStr = jc.value("shape").toString("cube");
            c.shape = (shapeStr == "slope") ? ShapeType::SLOPE : ShapeType::CUBE;
            c.slopeDir = static_cast<SlopeDirection>(jc.value("slopeDir").toInt(0));
            c.slopeHeightStart = jc.value("slopeHeightStart").toInt(0);
            c.slopeHeightEnd = jc.value("slopeHeightEnd").toInt(c.size.y);

            cubes.push_back(c);
        }

        return cubes;
    }

    QString SaveBakedBinary(const GeometryData& g, const QString& path)
    {
        QFile f(path);

        if (!f.open(QIODevice::WriteOnly))
            return {};

        QDataStream s(&f);

        s.setByteOrder(QDataStream::LittleEndian);

        quint32 vcount = static_cast<quint32>(g.vertices.size());
        quint32 icount = static_cast<quint32>(g.indices.size());

        s << quint32(0x4D415042) << quint32(1);
        s << vcount << icount;

        for (const Vertex& v : g.vertices)
            s << v.position.x() << v.position.y() << v.position.z() << v.normal.x() << v.normal.y() << v.normal.z() << v.texcoord.x() << v.texcoord.y();

        for (std::uint32_t i : g.indices)
            s << quint32(i);

        f.close();

        return path;
    }
}

static Grid3i DefaultOrigin()
{
    return Grid3i{0, 0, 0};
}

static Grid3i DefaultSize()
{
    return Grid3i{2, 2, 2};
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MapMaker)
{
    ui->setupUi(this);

    auto* hierarchyContainer = this->findChild<QWidget*>("ObjectHierarchyContents");
    auto* propertiesContainer = this->findChild<QWidget*>("PropertyEditorContents");

    impl = std::make_unique<Impl>();

    if (hierarchyContainer)
    {
        auto* h = new ObjectHierarchyWidget(hierarchyContainer);
        auto* layoutH = new QVBoxLayout();

        layoutH->setContentsMargins(0,0,0,0);
        layoutH->addWidget(h);
        hierarchyContainer->setLayout(layoutH);

        impl->hierarchy = h;
    }

    if (propertiesContainer)
    {
        auto* p = new PropertyEditorWidget(propertiesContainer);
        auto* layoutP = new QVBoxLayout();

        layoutP->setContentsMargins(0,0,0,0);
        layoutP->addWidget(p);
        propertiesContainer->setLayout(layoutP);

        impl->properties = p;
    }

    if (impl->hierarchy)
        impl->hierarchy->SetDocument(impl->document.get());

    if (impl->properties)
        impl->properties->SetDocument(impl->document.get());

    if (auto* vp = ui->Viewport)
        vp->SetDocument(impl->document.get());

    Cube& base = impl->document->AddCube(DefaultOrigin(), DefaultSize(), "Cube 0");
    impl->document->Select(base.id);

    QAction* actionAddCube = new QAction("Add Cube\tN", this);
    QAction* actionAddSlope = new QAction("Add Slope\tM", this);
    QAction* actionBakeExport = new QAction("Bake && Export...\tCtrl+E", this);

    Q_ASSERT(ui->MenuEdit);
    Q_ASSERT(ui->MenuFile);

    ui->MenuEdit->addAction(actionAddCube);
    ui->MenuEdit->addAction(actionAddSlope);

    QAction* actionImport = new QAction("Import...\tCtrl+O", this);
    QAction* actionExport = new QAction("Export...\tCtrl+E", this);

    Q_ASSERT(ui->MenuFile);
    ui->MenuFile->addAction(actionImport);
    ui->MenuFile->addAction(actionExport);

    connect(actionImport, &QAction::triggered, this, &MainWindow::OnImport);
    connect(actionExport, &QAction::triggered, this, &MainWindow::OnExport);

    if (auto* uiActionImport = this->findChild<QAction*>("ActionImport"))
        connect(uiActionImport, &QAction::triggered, this, &MainWindow::OnImport);

    if (auto* uiActionExport = this->findChild<QAction*>("ActionExport"))
        connect(uiActionExport, &QAction::triggered, this, &MainWindow::OnExport);

    if (auto* uiButtonImport = this->findChild<QAbstractButton*>("ImportButton"))
        connect(uiButtonImport, &QAbstractButton::clicked, this, &MainWindow::OnImport);

    if (auto* uiButtonExport = this->findChild<QAbstractButton*>("ExportButton"))
        connect(uiButtonExport, &QAbstractButton::clicked, this, &MainWindow::OnExport);

    connect(actionAddCube, &QAction::triggered, this, [this]()
    {
        const int idx = impl->document->GetCubes().size();
        Cube& c = impl->document->AddCube(Grid3i{idx * 3, 0, 0}, DefaultSize(), QString("Cube %1").arg(idx));
        impl->document->Select(c.id);
    });

    connect(actionAddSlope, &QAction::triggered, this, [this]()
    {
        const int idx = impl->document->GetCubes().size();
        Cube& c = impl->document->AddSlope(Grid3i{idx * 3, 0, 0}, DefaultSize(), QString("Slope %1").arg(idx), SlopeDirection::POSITIVE_Y);
        impl->document->Select(c.id);
    });

    connect(actionBakeExport, &QAction::triggered, this, [this]()
    {
        const QString folder = QFileDialog::getExistingDirectory(this, "Choose export folder");

        if (folder.isEmpty())
            return;

        GreedyBaker baker;
        GeometryData baked = baker.Bake(impl->document->GetCubes());

        const QString meshPath = folder + "/map_mesh.mapbin";
        const QString jsonPath = folder + "/map_authoring.mapx";

        SaveBakedBinary(baked, meshPath);
        SaveAuthoringJson(*impl->document, jsonPath);
    });

    editActions = std::make_unique<EditorActions>(impl->document.get(), this, ui->MenuEdit);
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::OnImport()
{
    const QString filePath = QFileDialog::getOpenFileName(this, "Import Authoring Map", QString(), "Map Authoring (*.mapx)");

    if (filePath.isEmpty())
        return;

    const auto loaded = LoadAuthoringJsonFull(filePath);

    if (loaded.cubes.isEmpty())
        return;

    impl->document->ClearAll();

    QVector<LoadedMap::LoadedMaterial> mats = loaded.materials;
    std::sort(mats.begin(), mats.end(), [](const auto& a, const auto& b){ return a.id < b.id; });

    QVector<int> idRemap;

    int maxId = -1;

    for (const auto& m : mats)
        maxId = std::max(maxId, m.id);

    idRemap.fill(-1, maxId + 1);

    for (const auto& m : mats)
    {
        const int newId = impl->document->CreateMaterial(m.tex);

        if (m.id >= 0)
        {
            if (m.id >= idRemap.size())
                idRemap.resize(m.id + 1, -1);

            idRemap[m.id] = newId;
        }
    }

    for (const Cube& src : loaded.cubes)
    {
        const int mappedMat = (src.materialId >= 0 && src.materialId < idRemap.size() && idRemap[src.materialId] >= 0) ? idRemap[src.materialId] : 0;

        Cube& dst = impl->document->AddCubeWithId(src.id, src.origin, src.size, src.name, mappedMat, src.shape, src.slopeDir, src.slopeHeightStart, src.slopeHeightEnd);

        impl->document->SetCubeUvX(dst.id, src.uvX);
        impl->document->SetCubeUvY(dst.id, src.uvY);
        impl->document->SetCubeUvZ(dst.id, src.uvZ);
    }

    if (!impl->document->GetCubes().isEmpty())
        impl->document->Select(impl->document->GetCubes().front().id);
}

void MainWindow::OnExport()
{
    const QString folder = QFileDialog::getExistingDirectory(this, "Choose export folder");

    if (folder.isEmpty())
        return;

    GreedyBaker baker;
    GeometryData baked = baker.Bake(impl->document->GetCubes());

    const QString meshPath = folder + "/map_mesh.mapbin";
    const QString jsonPath = folder + "/map_authoring.mapx";

    SaveBakedBinary(baked, meshPath);
    SaveAuthoringJson(*impl->document, jsonPath);
}

