#include "ui/editors/NameEditor.hpp"
#include "document/MapDocument.hpp"
#include <QHBoxLayout>
#include <QLabel>

NameEditor::NameEditor(bool& inRefreshRef)
    : inRefresh(inRefreshRef)
{
}

bool NameEditor::AppliesTo(const ecs::Registry& reg, ecs::Entity e) const
{
    return reg.Has<ecs::NameComponent>(e);
}

QWidget* NameEditor::CreateWidget(QWidget* parent)
{
    auto* row = new QWidget(parent);
    auto* layout = new QHBoxLayout(row);

    layout->setContentsMargins(0, 0, 0, 0);

    auto* label = new QLabel("Name", row);
    nameEdit = new QLineEdit(row);

    layout->addWidget(label);
    layout->addWidget(nameEdit, 1);

    QObject::connect(nameEdit, &QLineEdit::editingFinished, [this]() { Apply(); });

    return row;
}

void NameEditor::Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument*)
{
    nameEdit->setText(reg.Get<ecs::NameComponent>(e).name);
}

void NameEditor::Clear()
{
    nameEdit->setText(QString());
}

void NameEditor::Apply()
{
    if (inRefresh || !document)
        return;

    const QUuid id = document->GetSelection();
    if (id.isNull())
        return;

    const QString newName = nameEdit->text().trimmed();
    if (newName.isEmpty())
        return;

    ecs::Entity e = document->GetRegistry().FindByUuid(id);
    if (e == ecs::NullEntity)
        return;

    document->GetRegistry().Get<ecs::NameComponent>(e).name = newName;
    document->NotifyChanged();
}
