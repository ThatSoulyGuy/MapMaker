#pragma once

#include "ui/editors/IComponentEditor.hpp"
#include <QDoubleSpinBox>
#include <QGroupBox>

class GridTransformEditor : public IComponentEditor
{
public:
    explicit GridTransformEditor(bool& inRefreshRef);

    QString DisplayName() const override { return QStringLiteral("Transform"); }
    int Order() const override { return 10; }

    bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const override;
    QWidget* CreateWidget(QWidget* parent) override;
    void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) override;
    void Clear() override;
    void SetDocument(MapDocument* doc) override { document = doc; }

private:
    void Apply();

    MapDocument* document{nullptr};
    bool& inRefresh;

    QDoubleSpinBox* posX{nullptr};
    QDoubleSpinBox* posY{nullptr};
    QDoubleSpinBox* posZ{nullptr};
    QDoubleSpinBox* sizeX{nullptr};
    QDoubleSpinBox* sizeY{nullptr};
    QDoubleSpinBox* sizeZ{nullptr};
    QDoubleSpinBox* rotX{nullptr};
    QDoubleSpinBox* rotY{nullptr};
    QDoubleSpinBox* rotZ{nullptr};
    QWidget* rotationRow{nullptr};
};
