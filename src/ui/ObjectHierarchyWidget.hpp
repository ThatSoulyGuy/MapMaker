#ifndef OBJECTHIERARCHYWIDGET_HPP
#define OBJECTHIERARCHYWIDGET_HPP

#include <QWidget>
#include <QTreeWidget>
#include "document/MapDocument.hpp"

class ObjectHierarchyWidget : public QWidget
{
    Q_OBJECT

public:

    explicit ObjectHierarchyWidget(QWidget* parent = nullptr);
    void SetDocument(MapDocument* doc);

private:

    void Rebuild();

    QTreeWidget* tree{nullptr};
    MapDocument* document{nullptr};
};

#endif
