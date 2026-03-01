#pragma once

#include "ui/editors/IComponentEditor.hpp"
#include "document/MaterialStore.hpp"
#include <QRadioButton>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QGroupBox>
#include <QDoubleSpinBox>

class QFormLayout;

class MaterialEditor : public IComponentEditor
{
public:
    explicit MaterialEditor(bool& inRefreshRef);

    QString DisplayName() const override { return QStringLiteral("Material"); }
    int Order() const override { return 30; }

    bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const override;
    QWidget* CreateWidget(QWidget* parent) override;
    void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) override;
    void Clear() override;
    void SetDocument(MapDocument* doc) override { document = doc; }

    void OnMaterialChanged(int matId, const TextureSettings& s);

private:
    void ApplyMaterialUi();
    void SyncFromMaterial(const Material& m);

    struct SlotRow
    {
        QLineEdit* path{nullptr};
        QPushButton* browse{nullptr};
        QPushButton* clear{nullptr};
    };

    SlotRow MakeSlotRow(QFormLayout* form, const QString& label, QWidget* parent);

    MapDocument* document{nullptr};
    bool& inRefresh;

    // Base color (existing)
    QGroupBox* texturePanel{nullptr};
    QRadioButton* texTest{nullptr};
    QRadioButton* texCustom{nullptr};
    QLineEdit* texPath{nullptr};
    QPushButton* texBrowse{nullptr};
    QComboBox* wrapS{nullptr};
    QComboBox* wrapT{nullptr};
    QComboBox* minFilter{nullptr};
    QComboBox* magFilter{nullptr};

    // Additional texture slots
    SlotRow normalSlot;
    QDoubleSpinBox* normalStrengthSpin{nullptr};

    SlotRow roughnessSlot;
    QDoubleSpinBox* roughnessSpin{nullptr};

    SlotRow metallicSlot;
    QDoubleSpinBox* metallicSpin{nullptr};

    SlotRow specularSlot;
    QDoubleSpinBox* specularStrengthSpin{nullptr};

    SlotRow detailAlbedoSlot;
    SlotRow detailNormalSlot;
    QDoubleSpinBox* detailScaleSpin{nullptr};

    SlotRow emissionSlot;
    QDoubleSpinBox* emissionStrengthSpin{nullptr};

    SlotRow aoSlot;
    QDoubleSpinBox* aoStrengthSpin{nullptr};
};
