#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QScrollArea>
#include <vector>
#include <memory>

#include "ui/editors/IComponentEditor.hpp"

class MapDocument;
class MaterialEditor;

class PropertyEditorWidget : public QWidget
{
    Q_OBJECT

public:

    explicit PropertyEditorWidget(QWidget* parent = nullptr);
    void SetDocument(MapDocument* doc);

private:

    void Refresh();

    MapDocument* document{nullptr};
    bool inRefresh{false};

    struct EditorSlot
    {
        std::unique_ptr<IComponentEditor> editor;
        QWidget* widget{nullptr};
    };

    std::vector<EditorSlot> editors;
    QScrollArea* scrollArea{nullptr};
    QWidget* scrollContent{nullptr};
    QVBoxLayout* outerLayout{nullptr};

    MaterialEditor* materialEditor{nullptr};
};
