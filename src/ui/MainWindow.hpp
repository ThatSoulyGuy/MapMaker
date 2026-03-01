#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include "document/MapDocument.hpp"
#include "ui/ObjectHierarchyWidget.hpp"
#include "ui/PropertyEditorWidget.hpp"
#include <QMainWindow>

QT_BEGIN_NAMESPACE

namespace Ui
{
    class MapMaker;
}

QT_END_NAMESPACE

class EditorActions;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:

    class Impl
    {

    public:

        std::unique_ptr<MapDocument> document{std::make_unique<MapDocument>()};
        ObjectHierarchyWidget* hierarchy{nullptr};
        PropertyEditorWidget* properties{nullptr};
    };

    MainWindow(QWidget* = nullptr);
    ~MainWindow();

private slots:

    void OnNew();
    void OnImport();
    void OnExport();

private:

    Ui::MapMaker* ui;
    std::unique_ptr<Impl> impl;
    std::unique_ptr<EditorActions> editActions;

};

#endif
