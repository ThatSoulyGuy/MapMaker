#include "ObjectHierarchyWidget.hpp"
#include <QVBoxLayout>

ObjectHierarchyWidget::ObjectHierarchyWidget(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);

    tree = new QTreeWidget(this);
    tree->setHeaderHidden(true);
    layout->addWidget(tree);

    connect(tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* current, QTreeWidgetItem*)
    {
        if (!document)
            return;
        if (!current)
        {
            document->Select(QUuid());
            return;
        }

        const QUuid id = QUuid(current->data(0, Qt::UserRole).toString());
        document->Select(id);
    });
}

void ObjectHierarchyWidget::SetDocument(MapDocument* doc)
{
    document = doc;

    if (document)
    {
        connect(document, &MapDocument::DocumentChanged, this, [this](){ Rebuild(); });
        connect(document, &MapDocument::SelectionChanged, this, [this](){ Rebuild(); });

        Rebuild();
    }
}

void ObjectHierarchyWidget::Rebuild()
{
    if (!document)
        return;

    const QUuid selected = document->GetSelection();

    QSignalBlocker blocker(tree);

    tree->clear();

    for (const Cube& c : document->GetCubes())
    {
        auto* item = new QTreeWidgetItem();

        item->setText(0, c.name);
        item->setData(0, Qt::UserRole, c.id.toString());
        tree->addTopLevelItem(item);

        if (c.id == selected)
        {
            tree->setCurrentItem(item);
            item->setSelected(true);
        }
    }
}

