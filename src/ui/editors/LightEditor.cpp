#include "ui/editors/LightEditor.hpp"
#include "document/MapDocument.hpp"
#include <QFormLayout>
#include <QGroupBox>
#include <QColorDialog>
#include <QLabel>

LightEditor::LightEditor(bool& inRefreshRef)
    : inRefresh(inRefreshRef)
{
}

bool LightEditor::AppliesTo(const ecs::Registry& reg, ecs::Entity e) const
{
    return reg.Has<ecs::LightComponent>(e);
}

QWidget* LightEditor::CreateWidget(QWidget* parent)
{
    auto* panel = new QGroupBox("Light", parent);
    auto* form = new QFormLayout(panel);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);

    colorButton = new QPushButton(panel);
    colorButton->setFixedHeight(24);
    QObject::connect(colorButton, &QPushButton::clicked, [this]() { PickColor(); });
    form->addRow("Color", colorButton);

    intensitySpin = new QDoubleSpinBox(panel);
    intensitySpin->setRange(0.0, 10000.0);
    intensitySpin->setSingleStep(0.1);
    intensitySpin->setDecimals(2);
    intensitySpin->setKeyboardTracking(false);
    intensitySpin->setButtonSymbols(QAbstractSpinBox::PlusMinus);
    intensitySpin->setAccelerated(true);
    form->addRow("Intensity", intensitySpin);

    innerConeSpin = new QDoubleSpinBox(panel);
    innerConeSpin->setRange(0.0, 180.0);
    innerConeSpin->setSingleStep(5.0);
    innerConeSpin->setDecimals(1);
    innerConeSpin->setKeyboardTracking(false);
    innerConeSpin->setButtonSymbols(QAbstractSpinBox::PlusMinus);

    outerConeSpin = new QDoubleSpinBox(panel);
    outerConeSpin->setRange(0.0, 180.0);
    outerConeSpin->setSingleStep(5.0);
    outerConeSpin->setDecimals(1);
    outerConeSpin->setKeyboardTracking(false);
    outerConeSpin->setButtonSymbols(QAbstractSpinBox::PlusMinus);

    coneRow = new QWidget(panel);
    auto* coneLayout = new QFormLayout(coneRow);
    coneLayout->setContentsMargins(0, 0, 0, 0);
    coneLayout->addRow("Inner Cone", innerConeSpin);
    coneLayout->addRow("Outer Cone", outerConeSpin);
    form->addRow(coneRow);
    coneRow->setVisible(false);

    auto connectSpin = [this](QDoubleSpinBox* s)
    {
        QObject::connect(s, &QDoubleSpinBox::editingFinished, [this]() { Apply(); });
        QObject::connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), [this](double) { Apply(); });
    };

    connectSpin(intensitySpin);
    connectSpin(innerConeSpin);
    connectSpin(outerConeSpin);

    return panel;
}

void LightEditor::PickColor()
{
    QColor initial = QColor::fromRgbF(curR, curG, curB);
    QColor chosen = QColorDialog::getColor(initial, colorButton, "Light Color");
    if (!chosen.isValid())
        return;

    curR = static_cast<float>(chosen.redF());
    curG = static_cast<float>(chosen.greenF());
    curB = static_cast<float>(chosen.blueF());

    colorButton->setStyleSheet(
        QStringLiteral("background-color: %1; border: 1px solid #888;").arg(chosen.name()));

    Apply();
}

void LightEditor::Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument*)
{
    const auto& lc = reg.Get<ecs::LightComponent>(e);

    curR = lc.r;
    curG = lc.g;
    curB = lc.b;

    QColor col = QColor::fromRgbF(curR, curG, curB);
    colorButton->setStyleSheet(
        QStringLiteral("background-color: %1; border: 1px solid #888;").arg(col.name()));

    intensitySpin->setValue(static_cast<double>(lc.intensity));
    innerConeSpin->setValue(static_cast<double>(lc.innerConeAngle));
    outerConeSpin->setValue(static_cast<double>(lc.outerConeAngle));

    // Show cone angles only for spot lights
    bool isSpot = reg.Has<ecs::GameObjectComponent>(e) &&
                  reg.Get<ecs::GameObjectComponent>(e).type == GameObjectType::SPOT_LIGHT;
    coneRow->setVisible(isSpot);
}

void LightEditor::Clear()
{
    curR = curG = curB = 1.0f;
    colorButton->setStyleSheet(QString());
    intensitySpin->setValue(1.0);
    innerConeSpin->setValue(0.0);
    outerConeSpin->setValue(45.0);
    coneRow->setVisible(false);
}

void LightEditor::Apply()
{
    if (inRefresh || !document)
        return;

    const QUuid id = document->GetSelection();
    if (id.isNull())
        return;

    ecs::Entity e = document->GetRegistry().FindByUuid(id);
    if (e == ecs::NullEntity || !document->GetRegistry().Has<ecs::LightComponent>(e))
        return;

    auto& lc = document->GetRegistry().Get<ecs::LightComponent>(e);
    lc.r = curR;
    lc.g = curG;
    lc.b = curB;
    lc.intensity = static_cast<float>(intensitySpin->value());
    lc.innerConeAngle = static_cast<float>(innerConeSpin->value());
    lc.outerConeAngle = static_cast<float>(outerConeSpin->value());

    document->NotifyChanged();
}
