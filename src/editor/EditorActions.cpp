#include "editor/EditorActions.hpp"
#include <QGuiApplication>
#include <QMimeData>
#include <QKeySequence>

static const char* kMime = "application/x-mapentity-json";

static QJsonObject SerializeUv(const UvTransform& t)
{
    QJsonObject o;
    o["scale"]  = QJsonArray{ t.scale.x(),  t.scale.y()  };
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

QString EditorActions::MimeType() { return QString::fromLatin1(kMime); }

QJsonObject EditorActions::ToJson(const EntitySnapshot& s)
{
    QJsonObject o;
    o["id"] = s.id.toString();
    o["name"] = s.name;
    o["origin"] = QJsonArray{ static_cast<double>(s.origin.x), static_cast<double>(s.origin.y), static_cast<double>(s.origin.z) };
    o["size"]   = QJsonArray{ static_cast<double>(s.size.x),   static_cast<double>(s.size.y),   static_cast<double>(s.size.z)   };
    o["materialId"] = s.materialId;
    o["shape"] = (s.shape == ShapeType::CUBE) ? "cube" : "slope";
    o["slopeHeightAxis"] = static_cast<int>(s.slopeHeightAxis);
    o["slopeSweepAxis"] = static_cast<int>(s.slopeSweepAxis);
    o["slopeHeightStart"] = s.slopeHeightStart;
    o["slopeHeightEnd"] = s.slopeHeightEnd;
    o["uvX"] = SerializeUv(s.uvX);
    o["uvY"] = SerializeUv(s.uvY);
    o["uvZ"] = SerializeUv(s.uvZ);
    o["rotation"] = QJsonArray{ static_cast<double>(s.rotation.x), static_cast<double>(s.rotation.y), static_cast<double>(s.rotation.z) };
    if (s.gameObjectType.has_value())
    {
        o["gameObjectType"] = static_cast<int>(s.gameObjectType.value());
        o["lightR"] = static_cast<double>(s.lightR);
        o["lightG"] = static_cast<double>(s.lightG);
        o["lightB"] = static_cast<double>(s.lightB);
        o["lightIntensity"] = static_cast<double>(s.lightIntensity);
        o["lightInnerCone"] = static_cast<double>(s.lightInnerCone);
        o["lightOuterCone"] = static_cast<double>(s.lightOuterCone);
    }
    return o;
}

bool EditorActions::FromJson(const QJsonObject& obj, EntitySnapshot& out)
{
    if (!obj.contains("name") || !obj.contains("origin") || !obj.contains("size"))
        return false;

    out.id = QUuid(obj.value("id").toString());
    out.name = obj.value("name").toString();

    auto oA = obj.value("origin").toArray();
    auto sA = obj.value("size").toArray();

    if (oA.size() != 3 || sA.size() != 3)
        return false;

    out.origin = Vec3f{ static_cast<float>(oA[0].toDouble()), static_cast<float>(oA[1].toDouble()), static_cast<float>(oA[2].toDouble()) };
    out.size = Vec3f{ std::max(0.01f, static_cast<float>(sA[0].toDouble(1.0))), std::max(0.01f, static_cast<float>(sA[1].toDouble(1.0))), std::max(0.01f, static_cast<float>(sA[2].toDouble(1.0))) };
    out.materialId = obj.value("materialId").toInt(0);

    const QString shapeStr = obj.value("shape").toString("cube");
    out.shape = (shapeStr == "slope") ? ShapeType::SLOPE : ShapeType::CUBE;
    out.slopeHeightAxis = static_cast<SlopeDirection>(obj.value("slopeHeightAxis").toInt(
        obj.value("slopeDir").toInt(static_cast<int>(SlopeDirection::POSITIVE_Y))));
    out.slopeSweepAxis = static_cast<SlopeDirection>(obj.value("slopeSweepAxis").toInt(
        static_cast<int>(SlopeDirection::POSITIVE_Z)));
    out.slopeHeightStart = static_cast<float>(obj.value("slopeHeightStart").toDouble(0.0));
    out.slopeHeightEnd = static_cast<float>(obj.value("slopeHeightEnd").toDouble(static_cast<double>(out.size.y)));
    out.uvX = DeserializeUv(obj.value("uvX").toObject());
    out.uvY = DeserializeUv(obj.value("uvY").toObject());
    out.uvZ = DeserializeUv(obj.value("uvZ").toObject());

    if (obj.contains("rotation"))
    {
        auto rA = obj.value("rotation").toArray();
        if (rA.size() == 3)
            out.rotation = Vec3f{ static_cast<float>(rA[0].toDouble()), static_cast<float>(rA[1].toDouble()), static_cast<float>(rA[2].toDouble()) };
    }

    if (obj.contains("gameObjectType"))
    {
        out.gameObjectType = static_cast<GameObjectType>(obj.value("gameObjectType").toInt(0));
        out.lightR = static_cast<float>(obj.value("lightR").toDouble(1.0));
        out.lightG = static_cast<float>(obj.value("lightG").toDouble(1.0));
        out.lightB = static_cast<float>(obj.value("lightB").toDouble(1.0));
        out.lightIntensity = static_cast<float>(obj.value("lightIntensity").toDouble(1.0));
        out.lightInnerCone = static_cast<float>(obj.value("lightInnerCone").toDouble(0.0));
        out.lightOuterCone = static_cast<float>(obj.value("lightOuterCone").toDouble(45.0));
    }

    return true;
}

EntitySnapshot EditorActions::WithNewIdAndOffset(const EntitySnapshot& src, const Vec3f& offset)
{
    EntitySnapshot n = src;

    n.id = QUuid::createUuid();
    n.origin = Vec3f{ src.origin.x + offset.x, src.origin.y + offset.y, src.origin.z + offset.z };

    if (!n.name.isEmpty())
        n.name += " Copy";

    return n;
}

EditorActions::EditorActions(MapDocument* doc, QWidget* hostWidget, QMenu* editMenu, QObject* parent) : QObject(parent), document(doc), host(hostWidget), menu(editMenu)
{
    stack = new QUndoStack(this);

    actCut = new QAction("Cut", this);
    actCopy = new QAction("Copy", this);
    actPaste = new QAction("Paste", this);
    actDuplicate = new QAction("Duplicate", this);
    actDelete = new QAction(tr("Delete"), this);
    actUndo = new QAction("Undo", this);
    actRedo = new QAction("Redo", this);

    actCut->setShortcut(QKeySequence::Cut);
    actCopy->setShortcut(QKeySequence::Copy);
    actPaste->setShortcut(QKeySequence::Paste);
    actDuplicate->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    actDelete->setShortcut(QKeySequence(QKeySequence::Delete));
    actUndo->setShortcuts(QKeySequence::Undo);
    actRedo->setShortcuts({ QKeySequence(Qt::CTRL | Qt::Key_R), QKeySequence::Redo });

    for (QAction* a : { actCut, actCopy, actPaste, actDuplicate, actUndo, actRedo })
        a->setShortcutContext(Qt::ApplicationShortcut);

    connect(actCut, &QAction::triggered, this, &EditorActions::Cut);
    connect(actCopy, &QAction::triggered, this, &EditorActions::Copy);
    connect(actPaste, &QAction::triggered, this, &EditorActions::Paste);
    connect(actDuplicate, &QAction::triggered, this, &EditorActions::Duplicate);
    connect(actDelete, &QAction::triggered, this, &EditorActions::DeleteSelected);
    connect(actUndo, &QAction::triggered, this, &EditorActions::Undo);
    connect(actRedo, &QAction::triggered, this, &EditorActions::Redo);

    if (host)
    {
        host->addAction(actCut);
        host->addAction(actCopy);
        host->addAction(actPaste);
        host->addAction(actDuplicate);
        host->addAction(actDelete);
        host->addAction(actUndo);
        host->addAction(actRedo);
    }

    if (menu)
    {
        menu->addSeparator();
        menu->addAction(actUndo);
        menu->addAction(actRedo);
        menu->addSeparator();
        menu->addAction(actCut);
        menu->addAction(actCopy);
        menu->addAction(actPaste);
        menu->addAction(actDuplicate);
        menu->addAction(actDelete);
    }

    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &EditorActions::UpdateEnabledState);

    if (document)
    {
        connect(document, &MapDocument::SelectionChanged, this, &EditorActions::UpdateEnabledState);
        connect(document, &MapDocument::DocumentChanged, this, &EditorActions::UpdateEnabledState);
    }

    auto updateUndoText = [this](const QString& t)
    {
        actUndo->setText(t.isEmpty() ? tr("Undo") : tr("Undo %1").arg(t));
    };
    auto updateRedoText = [this](const QString& t)
    {
        actRedo->setText(t.isEmpty() ? tr("Redo") : tr("Redo %1").arg(t));
    };

    connect(stack, &QUndoStack::canUndoChanged, actUndo, &QAction::setEnabled);
    connect(stack, &QUndoStack::canRedoChanged, actRedo, &QAction::setEnabled);
    connect(stack, &QUndoStack::undoTextChanged, this, updateUndoText);
    connect(stack, &QUndoStack::redoTextChanged, this, updateRedoText);

    updateUndoText(stack->undoText());
    updateRedoText(stack->redoText());
    actUndo->setEnabled(stack->canUndo());
    actRedo->setEnabled(stack->canRedo());

    UpdateEnabledState();
}

void EditorActions::UpdateEnabledState()
{
    const bool hasSel = HasSelection();

    actCut->setEnabled(hasSel);
    actCopy->setEnabled(hasSel);
    actDuplicate->setEnabled(hasSel);
    actDelete->setEnabled(hasSel);

    const QMimeData* md = QGuiApplication::clipboard()->mimeData();
    const bool canPaste = md && (md->hasFormat(MimeType()) || md->hasText());

    actPaste->setEnabled(canPaste);
}

bool EditorActions::HasSelection() const
{
    return document && !document->GetSelection().isNull();
}

void EditorActions::DeleteSelected()
{
    if (!document || document->GetSelection().isNull())
        return;

    EntitySnapshot snap = document->TakeSnapshot(document->GetSelection());
    PushRemoveEntity(snap);
}

void EditorActions::Copy()
{
    if (!document || document->GetSelection().isNull())
        return;

    EntitySnapshot snap = document->TakeSnapshot(document->GetSelection());

    QJsonObject root;

    root["type"] = "mapentity-clip";
    root["version"] = 2;
    root["entities"] = QJsonArray{ ToJson(snap) };

    auto* md = new QMimeData();

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);

    md->setData(MimeType(), bytes);
    md->setText(QString("%1 (%2,%3,%4) size (%5,%6,%7)").arg(snap.name).arg(snap.origin.x).arg(snap.origin.y).arg(snap.origin.z).arg(snap.size.x).arg(snap.size.y).arg(snap.size.z));

    QGuiApplication::clipboard()->setMimeData(md);
}

void EditorActions::Cut()
{
    if (!document || document->GetSelection().isNull())
        return;

    Copy();

    EntitySnapshot snap = document->TakeSnapshot(document->GetSelection());
    PushRemoveEntity(snap);
}

void EditorActions::Paste()
{
    const QMimeData* md = QGuiApplication::clipboard()->mimeData();

    if (!md)
        return;

    EntitySnapshot snap{};

    if (md->hasFormat(MimeType()))
    {
        const QByteArray bytes = md->data(MimeType());
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);

        if (!doc.isObject())
            return;

        const QJsonObject root = doc.object();
        const auto arr = root.value("entities").toArray();

        if (arr.isEmpty())
            return;

        if (!FromJson(arr[0].toObject(), snap))
            return;
    }
    else if (md->hasText())
        return;

    EntitySnapshot pasted = WithNewIdAndOffset(snap, Vec3f{1.0f, 0.0f, 0.0f});

    if (pasted.gameObjectType.has_value() &&
        pasted.gameObjectType.value() == GameObjectType::PLAYER_START &&
        document && document->HasPlayerStart())
        return;

    PushAddEntity(pasted);
}

void EditorActions::Duplicate()
{
    if (!document || document->GetSelection().isNull())
        return;

    EntitySnapshot snap = document->TakeSnapshot(document->GetSelection());
    EntitySnapshot dup = WithNewIdAndOffset(snap, Vec3f{1.0f, 0.0f, 0.0f});

    if (dup.gameObjectType.has_value() &&
        dup.gameObjectType.value() == GameObjectType::PLAYER_START &&
        document->HasPlayerStart())
        return;

    PushAddEntity(dup);
}

void EditorActions::Undo()
{
    if (stack)
        stack->undo();
}

void EditorActions::Redo()
{
    if (stack)
        stack->redo();
}

void EditorActions::PushAddEntity(const EntitySnapshot& s)
{
    stack->push(new AddEntityCommand(document, s));
}

void EditorActions::PushRemoveEntity(const EntitySnapshot& s)
{
    stack->push(new RemoveEntityCommand(document, s));
}

AddEntityCommand::AddEntityCommand(MapDocument* d, const EntitySnapshot& snap, QUndoCommand* parent) : QUndoCommand(parent), doc(d), s(snap) { setText("Add Entity"); }

void AddEntityCommand::redo()
{
    if (!doc) return;

    doc->AddEntityFromSnapshot(s);
    doc->Select(s.id);

    applied = true;
}

void AddEntityCommand::undo()
{
    if (!doc || !applied)
        return;

    doc->RemoveEntity(s.id);
}

RemoveEntityCommand::RemoveEntityCommand(MapDocument* d, const EntitySnapshot& snap, QUndoCommand* parent) : QUndoCommand(parent), doc(d), s(snap) { setText("Remove Entity"); }

void RemoveEntityCommand::redo()
{
    if (!doc)
        return;

    doc->RemoveEntity(s.id);

    removed = true;
}

void RemoveEntityCommand::undo()
{
    if (!doc || !removed)
        return;

    doc->AddEntityFromSnapshot(s);
    doc->Select(s.id);
}
