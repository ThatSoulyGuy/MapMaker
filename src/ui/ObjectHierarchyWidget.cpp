#include "ui/ObjectHierarchyWidget.hpp"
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

    const auto& reg = document->GetRegistry();

    for (ecs::Entity e : reg.Alive())
    {
        const QUuid uuid = reg.GetUuid(e);
        const QString name = reg.Get<ecs::NameComponent>(e).name;
        const bool isGameObject = reg.Has<ecs::GameObjectComponent>(e);

        auto* item = new QTreeWidgetItem();

        item->setText(0, isGameObject ? QStringLiteral("[GO] %1").arg(name) : name);
        item->setData(0, Qt::UserRole, uuid.toString());
        tree->addTopLevelItem(item);

        if (uuid == selected)
        {
            tree->setCurrentItem(item);
            item->setSelected(true);
        }
    }
}
