#pragma once

#include <QObject>
#include <QAction>
#include <QMenu>
#include <QClipboard>
#include <QPointer>
#include <QUndoStack>
#include <QUndoCommand>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include "MapDocument.hpp"

struct CubeSnapshot
{
    QUuid id;
    QString name;
    Grid3i origin;
    Grid3i size;
    int materialId{0};
    ShapeType shape{ShapeType::CUBE};
    SlopeDirection slopeDir{SlopeDirection::POSITIVE_Y};
    float slopeHeightStart{0.0f};
    float slopeHeightEnd{1.0f};
};

class EditorActions : public QObject
{
    Q_OBJECT

public:

    explicit EditorActions(MapDocument* doc, QWidget* hostWidget, QMenu* editMenu = nullptr, QObject* parent = nullptr);

    QAction* actionCut() const
    {
        return actCut;
    }

    QAction* actionCopy() const
    {
        return actCopy;
    }

    QAction* actionPaste() const
    {
        return actPaste;
    }

    QAction* actionDuplicate() const
    {
        return actDuplicate;
    }

    QAction* actionDelete() const
    {
        return actDelete;
    }

    QAction* actionUndo() const
    {
        return actUndo;
    }

    QAction* actionRedo() const
    {
        return actRedo;
    }

    QUndoStack* undoStack() const { return stack; }

private slots:

    void UpdateEnabledState();

    void Cut();
    void Copy();
    void Paste();
    void Duplicate();
    void DeleteSelected();
    void Undo();
    void Redo();

private:

    static QString MimeType();
    static QJsonObject ToJson(const CubeSnapshot& s);
    static bool FromJson(const QJsonObject& obj, CubeSnapshot& out);
    static CubeSnapshot SnapshotFromCube(const Cube& c);

    bool HasSelection() const;
    const Cube* SelectedCube() const;

    void PushAddCube(const CubeSnapshot& s);
    void PushRemoveCube(const CubeSnapshot& s);

    static CubeSnapshot WithNewIdAndOffset(const CubeSnapshot& src, const Grid3i& offset);

private:

    QPointer<MapDocument> document;
    QPointer<QWidget> host;
    QPointer<QMenu> menu;

    QAction* actCut{nullptr};
    QAction* actCopy{nullptr};
    QAction* actPaste{nullptr};
    QAction* actDuplicate{nullptr};
    QAction* actDelete{nullptr};
    QAction* actUndo{nullptr};
    QAction* actRedo{nullptr};

    QUndoStack* stack{nullptr};
};

class AddCubeCommand : public QUndoCommand
{

public:

    AddCubeCommand(MapDocument* doc, const CubeSnapshot& snap, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:

    MapDocument* doc;
    CubeSnapshot s;

    bool applied{false};
};

class RemoveCubeCommand : public QUndoCommand
{

public:

    RemoveCubeCommand(MapDocument* doc, const CubeSnapshot& snap, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:

    MapDocument* doc;
    CubeSnapshot s;

    bool removed{false};
};
