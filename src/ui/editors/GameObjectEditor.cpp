#include "ui/editors/GameObjectEditor.hpp"
#include "document/MapDocument.hpp"
#include <QHBoxLayout>
#include <QLabel>

GameObjectEditor::GameObjectEditor(bool& inRefreshRef)
    : inRefresh(inRefreshRef)
{
}

bool GameObjectEditor::AppliesTo(const ecs::Registry& reg, ecs::Entity e) const
{
    return reg.Has<ecs::GameObjectComponent>(e);
}

QWidget* GameObjectEditor::CreateWidget(QWidget* parent)
{
    auto* row = new QWidget(parent);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);

    auto* label = new QLabel("Type", row);
    typeLabel = new QLabel(row);

    layout->addWidget(label);
    layout->addWidget(typeLabel, 1);

    return row;
}

void GameObjectEditor::Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument*)
{
    const auto& go = reg.Get<ecs::GameObjectComponent>(e);

    switch (go.type)
    {
    case GameObjectType::PLAYER_START: typeLabel->setText("Player Start"); break;
    case GameObjectType::POINT_LIGHT:  typeLabel->setText("Point Light");  break;
    case GameObjectType::SPOT_LIGHT:   typeLabel->setText("Spot Light");   break;
    case GameObjectType::SUN_LIGHT:    typeLabel->setText("Sun Light");    break;
    }
}

void GameObjectEditor::Clear()
{
    typeLabel->setText(QString());
}
