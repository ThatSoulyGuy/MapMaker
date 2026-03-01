#pragma once

#include "ui/editors/IComponentEditor.hpp"

class QLabel;

class GameObjectEditor : public IComponentEditor
{
public:
    explicit GameObjectEditor(bool& inRefreshRef);

    QString DisplayName() const override { return QStringLiteral("Game Object"); }
    int Order() const override { return 5; }

    bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const override;
    QWidget* CreateWidget(QWidget* parent) override;
    void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) override;
    void Clear() override;
    void SetDocument(MapDocument* doc) override { document = doc; }

private:
    MapDocument* document{nullptr};
    bool& inRefresh;
    QLabel* typeLabel{nullptr};
};
