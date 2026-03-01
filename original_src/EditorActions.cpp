#include "EditorActions.hpp"
#include <QGuiApplication>
#include <QMimeData>
#include <QKeySequence>

static const char* kMime = "application/x-mapcube-json";

QString EditorActions::MimeType() { return QString::fromLatin1(kMime); }

QJsonObject EditorActions::ToJson(const CubeSnapshot& s)
{
    QJsonObject o;
    o["id"] = s.id.toString();
    o["name"] = s.name;
    o["origin"] = QJsonArray{ s.origin.x, s.origin.y, s.origin.z };
    o["size"]   = QJsonArray{ s.size.x,   s.size.y,   s.size.z   };
    o["materialId"] = s.materialId;
    o["shape"] = (s.shape == ShapeType::CUBE) ? "cube" : "slope";
    o["slopeDir"] = static_cast<int>(s.slopeDir);
    o["slopeHeightStart"] = s.slopeHeightStart;
    o["slopeHeightEnd"] = s.slopeHeightEnd;
    return o;
}

bool EditorActions::FromJson(const QJsonObject& obj, CubeSnapshot& out)
{
    if (!obj.contains("name") || !obj.contains("origin") || !obj.contains("size"))
        return false;

    out.id = QUuid(obj.value("id").toString());
    out.name = obj.value("name").toString();

    auto oA = obj.value("origin").toArray();
    auto sA = obj.value("size").toArray();

    if (oA.size() != 3 || sA.size() != 3)
        return false;

    out.origin = Grid3i{ oA[0].toInt(), oA[1].toInt(), oA[2].toInt() };
    out.size = Grid3i{ std::max(1, sA[0].toInt()), std::max(1, sA[1].toInt()), std::max(1, sA[2].toInt()) };
    out.materialId = obj.value("materialId").toInt(0);

    const QString shapeStr = obj.value("shape").toString("cube");
    out.shape = (shapeStr == "slope") ? ShapeType::SLOPE : ShapeType::CUBE;
    out.slopeDir = static_cast<SlopeDirection>(obj.value("slopeDir").toInt(0));
    out.slopeHeightStart = static_cast<float>(obj.value("slopeHeightStart").toDouble(0.0));
    out.slopeHeightEnd = static_cast<float>(obj.value("slopeHeightEnd").toDouble(static_cast<double>(out.size.y)));

    return true;
}

CubeSnapshot EditorActions::SnapshotFromCube(const Cube& c)
{
    CubeSnapshot s;

    s.id = c.id;
    s.name = c.name;
    s.origin = c.origin;
    s.size = c.size;
    s.materialId = c.materialId;
    s.shape = c.shape;
    s.slopeDir = c.slopeDir;
    s.slopeHeightStart = c.slopeHeightStart;
    s.slopeHeightEnd = c.slopeHeightEnd;

    return s;
}

CubeSnapshot EditorActions::WithNewIdAndOffset(const CubeSnapshot& src, const Grid3i& offset)
{
    CubeSnapshot n = src;

    n.id = QUuid::createUuid();
    n.origin = Grid3i{ src.origin.x + offset.x, src.origin.y + offset.y, src.origin.z + offset.z };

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
        host->addAction(actDelete);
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

const Cube* EditorActions::SelectedCube() const
{
    return (document && !document->GetSelection().isNull()) ? document->FindCube(document->GetSelection()) : nullptr;
}

void EditorActions::DeleteSelected()
{
    if (const Cube* c = SelectedCube())
        PushRemoveCube(SnapshotFromCube(*c));
}

void EditorActions::Copy()
{
    if (const Cube* c = SelectedCube())
    {
        CubeSnapshot s = SnapshotFromCube(*c);

        QJsonObject root;

        root["type"] = "mapcube-clip";
        root["version"] = 1;
        root["cubes"] = QJsonArray{ ToJson(s) };

        auto* md = new QMimeData();

        const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);

        md->setData(MimeType(), bytes);
        md->setText(QString("%1 (%2,%3,%4) size (%5,%6,%7)").arg(s.name).arg(s.origin.x).arg(s.origin.y).arg(s.origin.z).arg(s.size.x).arg(s.size.y).arg(s.size.z));

        QGuiApplication::clipboard()->setMimeData(md);
    }
}

void EditorActions::Cut()
{
    if (const Cube* c = SelectedCube())
    {
        Copy();
        PushRemoveCube(SnapshotFromCube(*c));
    }
}

void EditorActions::Paste()
{
    const QMimeData* md = QGuiApplication::clipboard()->mimeData();

    if (!md)
        return;

    CubeSnapshot snap{};

    if (md->hasFormat(MimeType()))
    {
        const QByteArray bytes = md->data(MimeType());
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);

        if (!doc.isObject())
            return;

        const QJsonObject root = doc.object();
        const auto arr = root.value("cubes").toArray();

        if (arr.isEmpty())
            return;

        if (!FromJson(arr[0].toObject(), snap))
            return;
    }
    else if (md->hasText())
        return;

    CubeSnapshot pasted = WithNewIdAndOffset(snap, Grid3i{+1, 0, 0});
    PushAddCube(pasted);
}

void EditorActions::Duplicate()
{
    if (const Cube* c = SelectedCube())
    {
        CubeSnapshot dup = WithNewIdAndOffset(SnapshotFromCube(*c), Grid3i{+1, 0, 0});
        PushAddCube(dup);
    }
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

void EditorActions::PushAddCube(const CubeSnapshot& s)
{
    stack->push(new AddCubeCommand(document, s));
}

void EditorActions::PushRemoveCube(const CubeSnapshot& s)
{
    stack->push(new RemoveCubeCommand(document, s));
}

AddCubeCommand::AddCubeCommand(MapDocument* d, const CubeSnapshot& snap, QUndoCommand* parent) : QUndoCommand(parent), doc(d), s(snap) { setText("Add Cube"); }

void AddCubeCommand::redo()
{
    if (!doc) return;

    doc->AddCubeWithId(s.id, s.origin, s.size, s.name, s.materialId, s.shape, s.slopeDir, s.slopeHeightStart, s.slopeHeightEnd);
    doc->Select(s.id);

    applied = true;
}

void AddCubeCommand::undo()
{
    if (!doc || !applied)
        return;

    doc->RemoveCube(s.id);
}

RemoveCubeCommand::RemoveCubeCommand(MapDocument* d, const CubeSnapshot& snap, QUndoCommand* parent) : QUndoCommand(parent), doc(d), s(snap) { setText("Remove Cube"); }

void RemoveCubeCommand::redo()
{
    if (!doc)
        return;

    doc->RemoveCube(s.id);

    removed = true;
}

void RemoveCubeCommand::undo()
{
    if (!doc || !removed)
        return;

    doc->AddCubeWithId(s.id, s.origin, s.size, s.name, s.materialId, s.shape, s.slopeDir, s.slopeHeightStart, s.slopeHeightEnd);
    doc->Select(s.id);
}
