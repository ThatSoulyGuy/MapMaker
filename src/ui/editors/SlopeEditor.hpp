#pragma once

#include "ui/editors/IComponentEditor.hpp"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGroupBox>

class SlopeEditor : public IComponentEditor
{
public:
    explicit SlopeEditor(bool& inRefreshRef);

    QString DisplayName() const override { return QStringLiteral("Slope"); }
    int Order() const override { return 20; }

    bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const override;
    QWidget* CreateWidget(QWidget* parent) override;
    void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) override;
    void Clear() override;
    void SetDocument(MapDocument* doc) override { document = doc; }

private:
    void Apply();

    MapDocument* document{nullptr};
    bool& inRefresh;

    QComboBox* slopeHeightAxis{nullptr};
    QComboBox* slopeSweepAxis{nullptr};
    QDoubleSpinBox* slopeHeightStart{nullptr};
    QDoubleSpinBox* slopeHeightEnd{nullptr};
};
