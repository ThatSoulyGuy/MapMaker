#pragma once

#include "ui/editors/IComponentEditor.hpp"
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QWidget>

class LightEditor : public IComponentEditor
{
public:
    explicit LightEditor(bool& inRefreshRef);

    QString DisplayName() const override { return QStringLiteral("Light"); }
    int Order() const override { return 6; }

    bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const override;
    QWidget* CreateWidget(QWidget* parent) override;
    void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) override;
    void Clear() override;
    void SetDocument(MapDocument* doc) override { document = doc; }

private:
    void Apply();
    void PickColor();

    MapDocument* document{nullptr};
    bool& inRefresh;

    QPushButton* colorButton{nullptr};
    QDoubleSpinBox* intensitySpin{nullptr};
    QDoubleSpinBox* innerConeSpin{nullptr};
    QDoubleSpinBox* outerConeSpin{nullptr};
    QWidget* coneRow{nullptr};

    float curR{1.0f}, curG{1.0f}, curB{1.0f};
};
