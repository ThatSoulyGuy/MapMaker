#include "ui/MainWindow.hpp"
#include "editor/EditorActions.hpp"
#include "ui/Viewport.hpp"
#include "baking/GreedyBaker.hpp"
#include "baking/TextureUtils.hpp"
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QAbstractButton>
#include <QDataStream>
#include <QMessageBox>
#include "core/GridConstants.hpp"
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

    static QString SaveTestTextureToExportFolder(const QString& exportDir, int materialId)
    {
        QImage img = TextureUtils::MakeUvTestImage();

        const QString destName = QStringLiteral("mat_%1.png").arg(materialId);
        const QString destPath = QDir(exportDir).filePath(destName);

        img.save(destPath, "PNG");

        return destName;
    }

    static QJsonObject SerializeTextureSettingsForExport(const TextureSettings& ts, const QString& exportDir, int materialId)
    {
        QJsonObject o;
        o["useTestTexture"] = ts.useTestTexture;

        QString relFile;
        if (ts.useTestTexture)
            relFile = SaveTestTextureToExportFolder(exportDir, materialId);
        else if (!ts.customPath.isEmpty())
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

    // --- TextureSlot helpers (for non-base-color maps) ---

    static QString CopySlotTextureIntoExportFolder(const QString& srcPath, const QString& exportDir, int materialId, const QString& slotName)
    {
        if (srcPath.isEmpty())
            return QString();

        QFileInfo srcInfo(srcPath);
        if (!srcInfo.exists() || !srcInfo.isFile())
            return QString();

        const QString ext = srcInfo.suffix().isEmpty() ? QStringLiteral("png") : srcInfo.suffix();
        const QString destName = QStringLiteral("mat_%1_%2.%3").arg(materialId).arg(slotName).arg(ext);
        const QString destPath = QDir(exportDir).filePath(destName);

        if (QFileInfo(destPath).absoluteFilePath() != srcInfo.absoluteFilePath())
        {
            if (QFileInfo::exists(destPath))
                QFile::remove(destPath);
            QFile::copy(srcInfo.absoluteFilePath(), destPath);
        }

        return destName;
    }

    static QJsonObject SerializeTextureSlot(const TextureSlot& slot, const QString& exportDir, int materialId, const QString& slotName)
    {
        QJsonObject o;
        if (!slot.HasTexture())
            return o;

        const QString relFile = CopySlotTextureIntoExportFolder(slot.path, exportDir, materialId, slotName);
        o["file"] = relFile;
        o["wrapS"] = slot.wrapS;
        o["wrapT"] = slot.wrapT;
        o["minFilter"] = slot.minFilter;
        o["magFilter"] = slot.magFilter;

        return o;
    }

    static TextureSlot DeserializeTextureSlot(const QJsonObject& o, const QString& mapDir)
    {
        TextureSlot slot;
        if (o.isEmpty())
            return slot;

        const QString rel = o.value("file").toString();
        slot.path = rel.isEmpty() ? QString() : QDir(mapDir).filePath(rel);
        slot.wrapS = o.value("wrapS").toInt(slot.wrapS);
        slot.wrapT = o.value("wrapT").toInt(slot.wrapT);
        slot.minFilter = o.value("minFilter").toInt(slot.minFilter);
        slot.magFilter = o.value("magFilter").toInt(slot.magFilter);

        return slot;
    }

    QString SaveAuthoringJson(const MapDocument& doc, const QString& path)
    {
        QJsonObject root;
        root["formatVersion"] = 3;

        const QString exportDir = QFileInfo(path).absolutePath();

        QJsonArray jEntities;
        const auto& reg = doc.GetRegistry();

        for (ecs::Entity e : reg.Alive())
        {
            EntitySnapshot snap = doc.TakeSnapshot(reg.GetUuid(e));

            QJsonObject jc;
            jc["id"] = snap.id.toString();
            jc["name"] = snap.name;
            jc["origin"] = QJsonArray{ static_cast<double>(snap.origin.x), static_cast<double>(snap.origin.y), static_cast<double>(snap.origin.z) };
            jc["size"] = QJsonArray{ static_cast<double>(snap.size.x),   static_cast<double>(snap.size.y),   static_cast<double>(snap.size.z)   };
            jc["materialId"] = snap.materialId;
            jc["shape"] = (snap.shape == ShapeType::CUBE) ? "cube" : "slope";
            jc["slopeHeightAxis"] = static_cast<int>(snap.slopeHeightAxis);
            jc["slopeSweepAxis"] = static_cast<int>(snap.slopeSweepAxis);
            jc["slopeHeightStart"] = snap.slopeHeightStart;
            jc["slopeHeightEnd"] = snap.slopeHeightEnd;

            jc["uvX"] = SerializeUv(snap.uvX);
            jc["uvY"] = SerializeUv(snap.uvY);
            jc["uvZ"] = SerializeUv(snap.uvZ);

            jc["rotation"] = QJsonArray{ static_cast<double>(snap.rotation.x), static_cast<double>(snap.rotation.y), static_cast<double>(snap.rotation.z) };

            if (snap.gameObjectType.has_value())
            {
                jc["gameObjectType"] = static_cast<int>(snap.gameObjectType.value());
                jc["lightR"] = static_cast<double>(snap.lightR);
                jc["lightG"] = static_cast<double>(snap.lightG);
                jc["lightB"] = static_cast<double>(snap.lightB);
                jc["lightIntensity"] = static_cast<double>(snap.lightIntensity);
                jc["lightInnerCone"] = static_cast<double>(snap.lightInnerCone);
                jc["lightOuterCone"] = static_cast<double>(snap.lightOuterCone);
            }

            jEntities.push_back(jc);
        }

        root["cubes"] = jEntities;

        QJsonArray jMaterials;

        for (const auto& m : doc.GetMaterials())
        {
            QJsonObject jm;

            jm["id"]  = m.id;
            jm["tex"] = SerializeTextureSettingsForExport(m.tex, exportDir, m.id);

            // Additional texture maps
            jm["normalMap"]       = SerializeTextureSlot(m.normalMap,       exportDir, m.id, "normal");
            jm["normalStrength"]  = static_cast<double>(m.normalStrength);
            jm["roughnessMap"]    = SerializeTextureSlot(m.roughnessMap,    exportDir, m.id, "roughness");
            jm["roughness"]       = static_cast<double>(m.roughness);
            jm["metallicMap"]     = SerializeTextureSlot(m.metallicMap,     exportDir, m.id, "metallic");
            jm["metallic"]        = static_cast<double>(m.metallic);
            jm["specularMap"]     = SerializeTextureSlot(m.specularMap,     exportDir, m.id, "specular");
            jm["specularStrength"]= static_cast<double>(m.specularStrength);
            jm["detailAlbedoMap"] = SerializeTextureSlot(m.detailAlbedoMap, exportDir, m.id, "detailAlbedo");
            jm["detailNormalMap"] = SerializeTextureSlot(m.detailNormalMap, exportDir, m.id, "detailNormal");
            jm["detailScale"]     = static_cast<double>(m.detailScale);
            jm["emissionMap"]     = SerializeTextureSlot(m.emissionMap,     exportDir, m.id, "emission");
            jm["emissionStrength"]= static_cast<double>(m.emissionStrength);
            jm["aoMap"]           = SerializeTextureSlot(m.aoMap,           exportDir, m.id, "ao");
            jm["aoStrength"]      = static_cast<double>(m.aoStrength);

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
        struct LoadedMaterial { int id{0}; Material mat{}; };
        QVector<LoadedMaterial> materials;
        QVector<EntitySnapshot>  entities;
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
            lm.mat.id = lm.id;
            lm.mat.tex = DeserializeTextureSettings(jm.value("tex").toObject(), mapDir);

            // Additional texture maps (absent in v2 files → defaults)
            lm.mat.normalMap       = DeserializeTextureSlot(jm.value("normalMap").toObject(),       mapDir);
            lm.mat.normalStrength  = static_cast<float>(jm.value("normalStrength").toDouble(1.0));
            lm.mat.roughnessMap    = DeserializeTextureSlot(jm.value("roughnessMap").toObject(),    mapDir);
            lm.mat.roughness       = static_cast<float>(jm.value("roughness").toDouble(0.5));
            lm.mat.metallicMap     = DeserializeTextureSlot(jm.value("metallicMap").toObject(),     mapDir);
            lm.mat.metallic        = static_cast<float>(jm.value("metallic").toDouble(0.0));
            lm.mat.specularMap     = DeserializeTextureSlot(jm.value("specularMap").toObject(),     mapDir);
            lm.mat.specularStrength= static_cast<float>(jm.value("specularStrength").toDouble(0.5));
            lm.mat.detailAlbedoMap = DeserializeTextureSlot(jm.value("detailAlbedoMap").toObject(), mapDir);
            lm.mat.detailNormalMap = DeserializeTextureSlot(jm.value("detailNormalMap").toObject(), mapDir);
            lm.mat.detailScale     = static_cast<float>(jm.value("detailScale").toDouble(1.0));
            lm.mat.emissionMap     = DeserializeTextureSlot(jm.value("emissionMap").toObject(),     mapDir);
            lm.mat.emissionStrength= static_cast<float>(jm.value("emissionStrength").toDouble(1.0));
            lm.mat.aoMap           = DeserializeTextureSlot(jm.value("aoMap").toObject(),           mapDir);
            lm.mat.aoStrength      = static_cast<float>(jm.value("aoStrength").toDouble(1.0));

            out.materials.push_back(std::move(lm));
        }

        int unnamedIndex = 0;

        for (const QJsonValue& v : root.value("cubes").toArray())
        {
            const QJsonObject jc = v.toObject();
            EntitySnapshot snap;

            snap.id = QUuid(jc.value("id").toString());
            if (snap.id.isNull()) snap.id = QUuid::createUuid();

            snap.name = jc.value("name").toString(QString("Cube %1").arg(unnamedIndex++));

            const QJsonArray org = jc.value("origin").toArray();
            const QJsonArray siz = jc.value("size").toArray();

            snap.origin = Vec3f{ static_cast<float>(org[0].toDouble()), static_cast<float>(org[1].toDouble()), static_cast<float>(org[2].toDouble()) };
            snap.size = Vec3f{ std::max(0.01f, static_cast<float>(siz[0].toDouble(1.0))), std::max(0.01f, static_cast<float>(siz[1].toDouble(1.0))), std::max(0.01f, static_cast<float>(siz[2].toDouble(1.0))) };

            snap.materialId = jc.value("materialId").toInt(0);

            const QString shapeStr = jc.value("shape").toString("cube");
            snap.shape = (shapeStr == "slope") ? ShapeType::SLOPE : ShapeType::CUBE;
            snap.slopeHeightAxis = static_cast<SlopeDirection>(jc.value("slopeHeightAxis").toInt(
                jc.value("slopeDir").toInt(static_cast<int>(SlopeDirection::POSITIVE_Y))));
            snap.slopeSweepAxis = static_cast<SlopeDirection>(jc.value("slopeSweepAxis").toInt(
                static_cast<int>(SlopeDirection::POSITIVE_Z)));
            snap.slopeHeightStart = static_cast<float>(jc.value("slopeHeightStart").toDouble(0.0));
            snap.slopeHeightEnd = static_cast<float>(jc.value("slopeHeightEnd").toDouble(static_cast<double>(snap.size.y)));

            snap.uvX = DeserializeUv(jc.value("uvX").toObject());
            snap.uvY = DeserializeUv(jc.value("uvY").toObject());
            snap.uvZ = DeserializeUv(jc.value("uvZ").toObject());

            if (jc.contains("rotation"))
            {
                const QJsonArray rA = jc.value("rotation").toArray();
                if (rA.size() == 3)
                    snap.rotation = Vec3f{ static_cast<float>(rA[0].toDouble()), static_cast<float>(rA[1].toDouble()), static_cast<float>(rA[2].toDouble()) };
            }

            if (jc.contains("gameObjectType"))
            {
                snap.gameObjectType = static_cast<GameObjectType>(jc.value("gameObjectType").toInt(0));
                snap.lightR = static_cast<float>(jc.value("lightR").toDouble(1.0));
                snap.lightG = static_cast<float>(jc.value("lightG").toDouble(1.0));
                snap.lightB = static_cast<float>(jc.value("lightB").toDouble(1.0));
                snap.lightIntensity = static_cast<float>(jc.value("lightIntensity").toDouble(1.0));
                snap.lightInnerCone = static_cast<float>(jc.value("lightInnerCone").toDouble(0.0));
                snap.lightOuterCone = static_cast<float>(jc.value("lightOuterCone").toDouble(45.0));
            }

            out.entities.push_back(snap);
        }

        return out;
    }

    struct MaterialGroup
    {
        int materialId{0};
        QVector<Vertex> vertices;
        QVector<std::uint32_t> indices;
    };

    struct EmbeddedTextureSlot
    {
        TextureSlotType slotType{TextureSlotType::BASE_COLOR};
        quint32 width{0};
        quint32 height{0};
        quint32 wrapS{0};
        quint32 wrapT{0};
        quint32 minFilter{0};
        quint32 magFilter{0};
        QByteArray pixelData;
    };

    struct EmbeddedMaterial
    {
        int materialId{0};
        float normalStrength{1.0f};
        float roughness{0.5f};
        float metallic{0.0f};
        float specularStrength{0.5f};
        float detailScale{1.0f};
        float emissionStrength{1.0f};
        float aoStrength{1.0f};
        QVector<EmbeddedTextureSlot> texSlots;
    };

    struct GameObjectEntry
    {
        quint32 type;
        float x, y, z;
        float rx, ry, rz;
        // Light-only fields (written only for light types)
        float cr, cg, cb;
        float intensity;
        float innerCone, outerCone;  // spot light only
    };

    QString SaveBakedBinary(const QVector<GeometryData>& perEntity,
                            const ecs::Registry& registry,
                            const MaterialStore& materialStore,
                            const QString& path)
    {
        // --- Collect entity material IDs parallel to perEntity (skip imported) ---
        QVector<int> entityMaterialIds;
        for (ecs::Entity e : registry.Alive())
        {
            if (registry.Has<ecs::ImportedMeshComponent>(e))
                continue;
            entityMaterialIds.push_back(registry.Get<ecs::MaterialRefComponent>(e).materialId);
        }

        // --- Group geometry by material ID ---
        QMap<int, MaterialGroup> groups;

        for (int i = 0; i < perEntity.size(); ++i)
        {
            const auto& geo = perEntity[i];
            if (geo.indices.isEmpty())
                continue;

            const int matId = (i < entityMaterialIds.size()) ? entityMaterialIds[i] : 0;
            auto& g = groups[matId];
            g.materialId = matId;

            const quint32 baseVertex = static_cast<quint32>(g.vertices.size());
            g.vertices.append(geo.vertices);

            for (std::uint32_t idx : geo.indices)
                g.indices.push_back(baseVertex + idx);
        }

        // --- Helper: load an image from a TextureSlot path ---
        auto LoadSlotImage = [](const TextureSlot& slot) -> QImage
        {
            if (!slot.HasTexture())
                return {};
            QImage img;
            if (img.load(slot.path))
                return img.convertToFormat(QImage::Format_RGBA8888);
            return {};
        };

        // --- Build embedded materials for each unique material ---
        QVector<EmbeddedMaterial> embeddedMaterials;

        for (auto it = groups.constBegin(); it != groups.constEnd(); ++it)
        {
            const int matId = it.key();
            const Material& mat = materialStore.GetFull(matId);

            EmbeddedMaterial em;
            em.materialId = matId;
            em.normalStrength = mat.normalStrength;
            em.roughness = mat.roughness;
            em.metallic = mat.metallic;
            em.specularStrength = mat.specularStrength;
            em.detailScale = mat.detailScale;
            em.emissionStrength = mat.emissionStrength;
            em.aoStrength = mat.aoStrength;

            // Base color slot (always present)
            {
                QImage img;
                if (mat.tex.useTestTexture)
                    img = TextureUtils::MakeUvTestImage();
                else if (!mat.tex.customPath.isEmpty())
                {
                    if (!img.load(mat.tex.customPath))
                        img = TextureUtils::MakeUvTestImage();
                }
                else
                    img = TextureUtils::MakeUvTestImage();

                img = img.convertToFormat(QImage::Format_RGBA8888);

                EmbeddedTextureSlot ets;
                ets.slotType = TextureSlotType::BASE_COLOR;
                ets.width = static_cast<quint32>(img.width());
                ets.height = static_cast<quint32>(img.height());
                ets.wrapS = static_cast<quint32>(mat.tex.wrapS);
                ets.wrapT = static_cast<quint32>(mat.tex.wrapT);
                ets.minFilter = static_cast<quint32>(mat.tex.minFilter);
                ets.magFilter = static_cast<quint32>(mat.tex.magFilter);
                ets.pixelData = QByteArray(reinterpret_cast<const char*>(img.constBits()),
                                            static_cast<int>(img.sizeInBytes()));
                em.texSlots.push_back(std::move(ets));
            }

            // Helper to add a non-base-color slot (only if texture file exists)
            auto AddSlot = [&](TextureSlotType type, const TextureSlot& texSlot)
            {
                QImage img = LoadSlotImage(texSlot);
                if (img.isNull())
                    return;

                EmbeddedTextureSlot es;
                es.slotType = type;
                es.width = static_cast<quint32>(img.width());
                es.height = static_cast<quint32>(img.height());
                es.wrapS = static_cast<quint32>(texSlot.wrapS);
                es.wrapT = static_cast<quint32>(texSlot.wrapT);
                es.minFilter = static_cast<quint32>(texSlot.minFilter);
                es.magFilter = static_cast<quint32>(texSlot.magFilter);
                es.pixelData = QByteArray(reinterpret_cast<const char*>(img.constBits()),
                                           static_cast<int>(img.sizeInBytes()));
                em.texSlots.push_back(std::move(es));
            };

            AddSlot(TextureSlotType::NORMAL,        mat.normalMap);
            AddSlot(TextureSlotType::ROUGHNESS,     mat.roughnessMap);
            AddSlot(TextureSlotType::METALLIC,      mat.metallicMap);
            AddSlot(TextureSlotType::SPECULAR,      mat.specularMap);
            AddSlot(TextureSlotType::DETAIL_ALBEDO, mat.detailAlbedoMap);
            AddSlot(TextureSlotType::DETAIL_NORMAL, mat.detailNormalMap);
            AddSlot(TextureSlotType::EMISSION,      mat.emissionMap);
            AddSlot(TextureSlotType::AO,            mat.aoMap);

            embeddedMaterials.push_back(std::move(em));
        }

        // --- Collect game objects ---
        QVector<GameObjectEntry> gameObjects;
        for (ecs::Entity e : registry.Alive())
        {
            if (!registry.Has<ecs::GameObjectComponent>(e))
                continue;

            const auto& go = registry.Get<ecs::GameObjectComponent>(e);
            const auto& gt = registry.Get<ecs::GridTransformComponent>(e);

            GameObjectEntry entry;
            entry.type = static_cast<quint32>(go.type);
            entry.x = gt.origin.x * GRID_SIZE;
            entry.y = gt.origin.y * GRID_SIZE;
            entry.z = gt.origin.z * GRID_SIZE;
            entry.rx = gt.rotation.x;
            entry.ry = gt.rotation.y;
            entry.rz = gt.rotation.z;

            if (registry.Has<ecs::LightComponent>(e))
            {
                const auto& lc = registry.Get<ecs::LightComponent>(e);
                entry.cr = lc.r;
                entry.cg = lc.g;
                entry.cb = lc.b;
                entry.intensity = lc.intensity;
                entry.innerCone = lc.innerConeAngle;
                entry.outerCone = lc.outerConeAngle;
            }
            else
            {
                entry.cr = entry.cg = entry.cb = 1.0f;
                entry.intensity = 1.0f;
                entry.innerCone = 0.0f;
                entry.outerCone = 45.0f;
            }

            gameObjects.push_back(entry);
        }

        // --- Write v5 binary ---
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return {};

        QDataStream s(&f);
        s.setByteOrder(QDataStream::LittleEndian);
        s.setFloatingPointPrecision(QDataStream::SinglePrecision);

        // Header
        s << quint32(0x4D415042) << quint32(5);
        s << quint32(embeddedMaterials.size()) << quint32(groups.size());

        // Per-material data
        for (const auto& em : embeddedMaterials)
        {
            s << quint32(em.materialId);
            s << em.normalStrength << em.roughness << em.metallic << em.specularStrength;
            s << em.detailScale << em.emissionStrength << em.aoStrength;
            s << quint32(em.texSlots.size());

            for (const auto& ts : em.texSlots)
            {
                s << static_cast<quint32>(ts.slotType);
                s << ts.width << ts.height;
                s << ts.wrapS << ts.wrapT;
                s << ts.minFilter << ts.magFilter;
                s << quint32(ts.pixelData.size());
                s.writeRawData(ts.pixelData.constData(), ts.pixelData.size());
            }
        }

        // Geometry groups (unchanged from v2)
        for (auto it = groups.constBegin(); it != groups.constEnd(); ++it)
        {
            const auto& g = it.value();
            s << quint32(g.materialId);
            s << quint32(g.vertices.size()) << quint32(g.indices.size());

            for (const Vertex& v : g.vertices)
                s << v.position.x() << v.position.y() << v.position.z()
                  << v.normal.x() << v.normal.y() << v.normal.z()
                  << v.texcoord.x() << v.texcoord.y();

            for (std::uint32_t idx : g.indices)
                s << quint32(idx);
        }

        // Game object table (v5) — variable-size entries keyed by type
        s << quint32(gameObjects.size());
        for (const auto& go : gameObjects)
        {
            s << go.type
              << go.x << go.y << go.z
              << go.rx << go.ry << go.rz;

            // Light types additionally store color + intensity
            if (go.type >= 1) // POINT_LIGHT, SPOT_LIGHT, SUN_LIGHT
            {
                s << go.cr << go.cg << go.cb << go.intensity;

                // Spot lights additionally store cone angles
                if (go.type == 2) // SPOT_LIGHT
                    s << go.innerCone << go.outerCone;
            }
        }

        f.close();
        return path;
    }

    struct ParsedMapBinTexture
    {
        int materialId{0};
        quint32 width{0}, height{0};
        quint32 wrapS{0}, wrapT{0};
        quint32 minFilter{0}, magFilter{0};
        QByteArray pixelData;
    };

    struct ParsedMapBinGroup
    {
        int materialId{0};
        GeometryData geometry;
    };

    struct ParsedMapBin
    {
        QVector<ParsedMapBinTexture> textures;
        QVector<ParsedMapBinGroup> groups;
        QVector3D aabbMin;
        QVector3D aabbMax;
        bool valid{false};
    };

    ParsedMapBin LoadMapBin(const QString& path)
    {
        ParsedMapBin result;

        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return result;

        QDataStream s(&f);
        s.setByteOrder(QDataStream::LittleEndian);
        s.setFloatingPointPrecision(QDataStream::SinglePrecision);

        quint32 magic{0}, version{0}, materialCount{0}, groupCount{0};
        s >> magic >> version >> materialCount >> groupCount;

        if (magic != 0x4D415042 || (version != 2 && version != 3 && version != 4 && version != 5))
            return result;

        if (version == 2)
        {
            // v2: flat texture table (one texture per material)
            for (quint32 t = 0; t < materialCount; ++t)
            {
                ParsedMapBinTexture tex;
                quint32 matId, w, h, wS, wT, mnF, mgF, pixSize;
                s >> matId >> w >> h >> wS >> wT >> mnF >> mgF >> pixSize;

                tex.materialId = static_cast<int>(matId);
                tex.width = w;
                tex.height = h;
                tex.wrapS = wS;
                tex.wrapT = wT;
                tex.minFilter = mnF;
                tex.magFilter = mgF;
                tex.pixelData.resize(static_cast<int>(pixSize));
                s.readRawData(tex.pixelData.data(), static_cast<int>(pixSize));

                result.textures.push_back(std::move(tex));
            }
        }
        else // version == 3 or 4
        {
            // v3+: per-material blocks with scalar properties + multiple texture slots
            for (quint32 m = 0; m < materialCount; ++m)
            {
                quint32 matId;
                s >> matId;

                // Read 8 scalar floats (not used in viewport rendering, skip)
                float scalars[7];
                for (int i = 0; i < 7; ++i)
                    s >> scalars[i];

                quint32 slotCount;
                s >> slotCount;

                for (quint32 sl = 0; sl < slotCount; ++sl)
                {
                    quint32 slotType, w, h, wS, wT, mnF, mgF, pixSize;
                    s >> slotType >> w >> h >> wS >> wT >> mnF >> mgF >> pixSize;

                    QByteArray pixelData(static_cast<int>(pixSize), Qt::Uninitialized);
                    s.readRawData(pixelData.data(), static_cast<int>(pixSize));

                    // Only keep BASE_COLOR slots for viewport rendering
                    if (slotType == static_cast<quint32>(TextureSlotType::BASE_COLOR))
                    {
                        ParsedMapBinTexture tex;
                        tex.materialId = static_cast<int>(matId);
                        tex.width = w;
                        tex.height = h;
                        tex.wrapS = wS;
                        tex.wrapT = wT;
                        tex.minFilter = mnF;
                        tex.magFilter = mgF;
                        tex.pixelData = std::move(pixelData);
                        result.textures.push_back(std::move(tex));
                    }
                }
            }
        }

        // Read geometry groups (same layout for v2 and v3)
        bool firstVert = true;

        for (quint32 g = 0; g < groupCount; ++g)
        {
            quint32 matId, vertexCount, indexCount;
            s >> matId >> vertexCount >> indexCount;

            ParsedMapBinGroup grp;
            grp.materialId = static_cast<int>(matId);

            for (quint32 v = 0; v < vertexCount; ++v)
            {
                float px, py, pz, nx, ny, nz, u, uv;
                s >> px >> py >> pz >> nx >> ny >> nz >> u >> uv;

                Vertex vert;
                vert.position = QVector3D(px, py, pz);
                vert.normal   = QVector3D(nx, ny, nz);
                vert.texcoord = QVector2D(u, uv);
                grp.geometry.vertices.push_back(vert);

                if (firstVert)
                {
                    result.aabbMin = result.aabbMax = vert.position;
                    firstVert = false;
                }
                else
                {
                    result.aabbMin.setX(std::min(result.aabbMin.x(), px));
                    result.aabbMin.setY(std::min(result.aabbMin.y(), py));
                    result.aabbMin.setZ(std::min(result.aabbMin.z(), pz));
                    result.aabbMax.setX(std::max(result.aabbMax.x(), px));
                    result.aabbMax.setY(std::max(result.aabbMax.y(), py));
                    result.aabbMax.setZ(std::max(result.aabbMax.z(), pz));
                }
            }

            for (quint32 i = 0; i < indexCount; ++i)
            {
                quint32 idx;
                s >> idx;
                grp.geometry.indices.push_back(idx);
            }

            result.groups.push_back(std::move(grp));
        }

        // Game object table
        if (version == 4)
        {
            quint32 goCount{0};
            s >> goCount;
            for (quint32 i = 0; i < goCount; ++i)
            {
                quint32 goType;
                float gx, gy, gz;
                s >> goType >> gx >> gy >> gz;
            }
        }
        else if (version >= 5)
        {
            quint32 goCount{0};
            s >> goCount;
            for (quint32 i = 0; i < goCount; ++i)
            {
                quint32 goType;
                float gx, gy, gz, rx, ry, rz;
                s >> goType >> gx >> gy >> gz >> rx >> ry >> rz;

                if (goType >= 1) // light types
                {
                    float cr, cg, cb, intensity;
                    s >> cr >> cg >> cb >> intensity;

                    if (goType == 2) // spot light
                    {
                        float innerCone, outerCone;
                        s >> innerCone >> outerCone;
                    }
                }
            }
        }

        f.close();
        result.valid = !firstVert;
        return result;
    }
}

static Vec3f DefaultOrigin()
{
    return Vec3f{0, 0, 0};
}

static Vec3f DefaultSize()
{
    return Vec3f{2, 2, 2};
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

    QUuid baseId = impl->document->AddEntity(DefaultOrigin(), DefaultSize(), "Cube 0");
    impl->document->Select(baseId);

    // --- Edit menu: Add Cube / Add Slope (before EditorActions so they appear first) ---

    QAction* actionAddCube = new QAction("Add Cube", this);
    actionAddCube->setShortcut(QKeySequence(Qt::Key_N));
    actionAddCube->setShortcutContext(Qt::ApplicationShortcut);

    QAction* actionAddSlope = new QAction("Add Slope", this);
    actionAddSlope->setShortcut(QKeySequence(Qt::Key_M));
    actionAddSlope->setShortcutContext(Qt::ApplicationShortcut);

    QAction* actionSpawnPlayerStart = new QAction("Spawn Player Start", this);
    actionSpawnPlayerStart->setShortcut(QKeySequence(Qt::Key_P));
    actionSpawnPlayerStart->setShortcutContext(Qt::ApplicationShortcut);

    QAction* actionAddPointLight = new QAction("Add Point Light", this);
    QAction* actionAddSpotLight  = new QAction("Add Spot Light", this);
    QAction* actionAddSunLight   = new QAction("Add Sun Light", this);

    Q_ASSERT(ui->MenuEdit);
    Q_ASSERT(ui->MenuFile);

    ui->MenuEdit->addAction(actionAddCube);
    ui->MenuEdit->addAction(actionAddSlope);
    ui->MenuEdit->addSeparator();
    ui->MenuEdit->addAction(actionSpawnPlayerStart);
    ui->MenuEdit->addSeparator();
    ui->MenuEdit->addAction(actionAddPointLight);
    ui->MenuEdit->addAction(actionAddSpotLight);
    ui->MenuEdit->addAction(actionAddSunLight);

    // --- EditorActions (Undo/Redo/Cut/Copy/Paste/Duplicate/Delete) ---

    editActions = std::make_unique<EditorActions>(impl->document.get(), this, ui->MenuEdit);

    // --- File menu: New / Import / Export / Bake & Export ---

    QAction* actionNew = new QAction("New", this);
    actionNew->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    actionNew->setShortcutContext(Qt::ApplicationShortcut);

    QAction* actionImport = new QAction("Import...", this);
    actionImport->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
    actionImport->setShortcutContext(Qt::ApplicationShortcut);

    QAction* actionExport = new QAction("Export...", this);
    actionExport->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    actionExport->setShortcutContext(Qt::ApplicationShortcut);

    QAction* actionBakeExport = new QAction("Bake && Export...", this);
    actionBakeExport->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E));
    actionBakeExport->setShortcutContext(Qt::ApplicationShortcut);

    ui->MenuFile->addAction(actionNew);
    ui->MenuFile->addSeparator();
    ui->MenuFile->addAction(actionImport);
    ui->MenuFile->addAction(actionExport);
    ui->MenuFile->addSeparator();
    ui->MenuFile->addAction(actionBakeExport);

    connect(actionNew, &QAction::triggered, this, &MainWindow::OnNew);
    connect(actionImport, &QAction::triggered, this, &MainWindow::OnImport);
    connect(actionExport, &QAction::triggered, this, &MainWindow::OnExport);

    connect(actionBakeExport, &QAction::triggered, this, [this]()
    {
        const QString folder = QFileDialog::getExistingDirectory(this, "Choose export folder");

        if (folder.isEmpty())
            return;

        GreedyBaker baker;
        const auto& reg = impl->document->GetRegistry();
        QVector<GeometryData> perEntity = baker.BakePerOwner(reg);

        SaveBakedBinary(perEntity, reg, impl->document->GetMaterialStore(), folder + "/map_mesh.mapbin");
    });

    QAction* actionLoadMapbin = new QAction("Load .mapbin...", this);
    ui->MenuFile->addAction(actionLoadMapbin);

    connect(actionLoadMapbin, &QAction::triggered, this, [this]()
    {
        const QString filePath = QFileDialog::getOpenFileName(this, "Load .mapbin", QString(), "MapBin Files (*.mapbin)");

        if (filePath.isEmpty())
            return;

        ParsedMapBin parsed = LoadMapBin(filePath);

        if (!parsed.valid)
        {
            QMessageBox::warning(this, "Load .mapbin", "Failed to load or file contains no geometry.");
            return;
        }

        // Center vertices relative to AABB min so model matrix controls position
        const QVector3D offset = parsed.aabbMin;
        for (auto& grp : parsed.groups)
            for (auto& v : grp.geometry.vertices)
                v.position -= offset;

        // Compute entity origin and size in grid units
        const QVector3D extent = parsed.aabbMax - parsed.aabbMin;
        const Vec3f entOrigin{offset.x() / GRID_SIZE, offset.y() / GRID_SIZE, offset.z() / GRID_SIZE};
        const Vec3f entSize{std::max(0.01f, extent.x() / GRID_SIZE),
                            std::max(0.01f, extent.y() / GRID_SIZE),
                            std::max(0.01f, extent.z() / GRID_SIZE)};

        // Create entity in the document
        const QString name = QFileInfo(filePath).baseName();
        QUuid uuid = QUuid::createUuid();
        auto& reg = impl->document->GetRegistry();
        ecs::Entity e = reg.Create(uuid);
        reg.Emplace<ecs::NameComponent>(e, ecs::NameComponent{name});
        reg.Emplace<ecs::GridTransformComponent>(e, ecs::GridTransformComponent{entOrigin, entSize});
        reg.Emplace<ecs::ImportedMeshComponent>(e);

        impl->document->Select(uuid);

        // Build per-material texture lookup
        QHash<int, const ParsedMapBinTexture*> texLookup;
        for (const auto& tex : parsed.textures)
            texLookup.insert(tex.materialId, &tex);

        // Build Viewport input: one entry per geometry group with matching texture
        QVector<ViewportWidget::ImportedMeshInput> inputs;
        for (const auto& grp : parsed.groups)
        {
            ViewportWidget::ImportedMeshInput inp;
            inp.geometry = grp.geometry;

            const auto* tex = texLookup.value(grp.materialId, nullptr);
            if (tex)
            {
                inp.texWidth = tex->width;
                inp.texHeight = tex->height;
                inp.wrapS = tex->wrapS;
                inp.wrapT = tex->wrapT;
                inp.minFilter = tex->minFilter;
                inp.magFilter = tex->magFilter;
                inp.pixelData = tex->pixelData;
            }

            inputs.push_back(std::move(inp));
        }

        ui->Viewport->SetImportedMesh(uuid, inputs);
    });

    // --- Add Cube / Add Slope through undo stack ---

    connect(actionAddCube, &QAction::triggered, this, [this]()
    {
        const int idx = static_cast<int>(impl->document->GetRegistry().Alive().size());

        EntitySnapshot snap;
        snap.id = QUuid::createUuid();
        snap.name = QString("Cube %1").arg(idx);
        snap.origin = Vec3f{static_cast<float>(idx * 3), 0, 0};
        snap.size = DefaultSize();
        snap.shape = ShapeType::CUBE;
        snap.materialId = impl->document->CreateMaterial();

        editActions->PushAddEntity(snap);
    });

    connect(actionAddSlope, &QAction::triggered, this, [this]()
    {
        const int idx = static_cast<int>(impl->document->GetRegistry().Alive().size());

        EntitySnapshot snap;
        snap.id = QUuid::createUuid();
        snap.name = QString("Slope %1").arg(idx);
        snap.origin = Vec3f{static_cast<float>(idx * 3), 0, 0};
        snap.size = DefaultSize();
        snap.shape = ShapeType::SLOPE;
        snap.slopeHeightAxis = SlopeDirection::POSITIVE_Y;
        snap.slopeSweepAxis = SlopeDirection::POSITIVE_Z;
        snap.slopeHeightStart = 0.0f;
        snap.slopeHeightEnd = DefaultSize().y;
        snap.materialId = impl->document->CreateMaterial();

        editActions->PushAddEntity(snap);
    });

    connect(actionSpawnPlayerStart, &QAction::triggered, this, [this]()
    {
        if (impl->document->HasPlayerStart())
        {
            QMessageBox::information(this, "Player Start", "A Player Start already exists in this map.\nOnly one is allowed.");
            return;
        }

        const int idx = static_cast<int>(impl->document->GetRegistry().Alive().size());

        EntitySnapshot snap;
        snap.id = QUuid::createUuid();
        snap.name = QStringLiteral("Player Start");
        snap.origin = Vec3f{static_cast<float>(idx * 3), 0, 0};
        snap.size = Vec3f{1.0f, 2.0f, 1.0f};
        snap.gameObjectType = GameObjectType::PLAYER_START;

        editActions->PushAddEntity(snap);
    });

    auto spawnLight = [this](GameObjectType type, const QString& name)
    {
        const int idx = static_cast<int>(impl->document->GetRegistry().Alive().size());

        EntitySnapshot snap;
        snap.id = QUuid::createUuid();
        snap.name = name;
        snap.origin = Vec3f{static_cast<float>(idx * 3), 0, 0};
        snap.size = Vec3f{1.0f, 1.0f, 1.0f};
        snap.gameObjectType = type;

        editActions->PushAddEntity(snap);
    };

    connect(actionAddPointLight, &QAction::triggered, this, [this, spawnLight]()
    {
        spawnLight(GameObjectType::POINT_LIGHT, QStringLiteral("Point Light"));
    });

    connect(actionAddSpotLight, &QAction::triggered, this, [this, spawnLight]()
    {
        spawnLight(GameObjectType::SPOT_LIGHT, QStringLiteral("Spot Light"));
    });

    connect(actionAddSunLight, &QAction::triggered, this, [this, spawnLight]()
    {
        spawnLight(GameObjectType::SUN_LIGHT, QStringLiteral("Sun Light"));
    });
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::OnNew()
{
    editActions->undoStack()->clear();
    impl->document->ClearAll();

    QUuid id = impl->document->AddEntity(DefaultOrigin(), DefaultSize(), "Cube 0");
    impl->document->Select(id);
}

void MainWindow::OnImport()
{
    const QString filePath = QFileDialog::getOpenFileName(this, "Import Authoring Map", QString(), "Map Authoring (*.mapx)");

    if (filePath.isEmpty())
        return;

    const auto loaded = LoadAuthoringJsonFull(filePath);

    if (loaded.entities.isEmpty())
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
        const int newId = impl->document->CreateMaterial(m.mat.tex);
        impl->document->SetMaterial(newId, m.mat);

        if (m.id >= 0)
        {
            if (m.id >= idRemap.size())
                idRemap.resize(m.id + 1, -1);

            idRemap[m.id] = newId;
        }
    }

    QUuid firstId;
    bool hasPlayerStart = false;

    for (EntitySnapshot snap : loaded.entities)
    {
        // Skip duplicate player starts
        if (snap.gameObjectType.has_value() &&
            snap.gameObjectType.value() == GameObjectType::PLAYER_START)
        {
            if (hasPlayerStart)
                continue;
            hasPlayerStart = true;
        }

        if (!snap.gameObjectType.has_value())
        {
            const int mappedMat = (snap.materialId >= 0 && snap.materialId < idRemap.size() && idRemap[snap.materialId] >= 0) ? idRemap[snap.materialId] : 0;
            snap.materialId = mappedMat;
        }

        QUuid id = impl->document->AddEntityFromSnapshot(snap);

        if (firstId.isNull())
            firstId = id;
    }

    if (!firstId.isNull())
        impl->document->Select(firstId);
}

void MainWindow::OnExport()
{
    const QString folder = QFileDialog::getExistingDirectory(this, "Choose export folder");

    if (folder.isEmpty())
        return;

    SaveAuthoringJson(*impl->document, folder + "/map_authoring.mapx");
}
