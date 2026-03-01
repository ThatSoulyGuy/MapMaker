#pragma once

#include "ui/editors/IComponentEditor.hpp"
#include <QLineEdit>

class NameEditor : public IComponentEditor
{
public:
    explicit NameEditor(bool& inRefreshRef);

    QString DisplayName() const override { return QStringLiteral("Name"); }
    int Order() const override { return 0; }

    bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const override;
    QWidget* CreateWidget(QWidget* parent) override;
    void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) override;
    void Clear() override;
    void SetDocument(MapDocument* doc) override { document = doc; }

private:
    void Apply();

    MapDocument* document{nullptr};
    bool& inRefresh;
    QLineEdit* nameEdit{nullptr};
};
