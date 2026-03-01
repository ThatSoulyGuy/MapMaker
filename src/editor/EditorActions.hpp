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
#include "document/MapDocument.hpp"

class EditorActions : public QObject
{
    Q_OBJECT

public:

    explicit EditorActions(MapDocument* doc, QWidget* hostWidget, QMenu* editMenu = nullptr, QObject* parent = nullptr);

    QAction* actionCut() const { return actCut; }
    QAction* actionCopy() const { return actCopy; }
    QAction* actionPaste() const { return actPaste; }
    QAction* actionDuplicate() const { return actDuplicate; }
    QAction* actionDelete() const { return actDelete; }
    QAction* actionUndo() const { return actUndo; }
    QAction* actionRedo() const { return actRedo; }

    QUndoStack* undoStack() const { return stack; }

    void PushAddEntity(const EntitySnapshot& s);
    void PushRemoveEntity(const EntitySnapshot& s);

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
    static QJsonObject ToJson(const EntitySnapshot& s);
    static bool FromJson(const QJsonObject& obj, EntitySnapshot& out);

    bool HasSelection() const;

    static EntitySnapshot WithNewIdAndOffset(const EntitySnapshot& src, const Vec3f& offset);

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

class AddEntityCommand : public QUndoCommand
{

public:

    AddEntityCommand(MapDocument* doc, const EntitySnapshot& snap, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:

    MapDocument* doc;
    EntitySnapshot s;

    bool applied{false};
};

class RemoveEntityCommand : public QUndoCommand
{

public:

    RemoveEntityCommand(MapDocument* doc, const EntitySnapshot& snap, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:

    MapDocument* doc;
    EntitySnapshot s;

    bool removed{false};
};
