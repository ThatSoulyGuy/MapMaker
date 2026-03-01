#include "ui/editors/GridTransformEditor.hpp"
#include "ui/editors/EditorWidgetUtils.hpp"
#include "document/MapDocument.hpp"
#include "core/Snapping.hpp"
#include <QFormLayout>

GridTransformEditor::GridTransformEditor(bool& inRefreshRef)
    : inRefresh(inRefreshRef)
{
}

bool GridTransformEditor::AppliesTo(const ecs::Registry& reg, ecs::Entity e) const
{
    return reg.Has<ecs::GridTransformComponent>(e);
}

QWidget* GridTransformEditor::CreateWidget(QWidget* parent)
{
    auto* panel = new QGroupBox("Transform", parent);
    auto* form = new QFormLayout(panel);

    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);

    posX = new QDoubleSpinBox(panel);
    posY = new QDoubleSpinBox(panel);
    posZ = new QDoubleSpinBox(panel);
    sizeX = new QDoubleSpinBox(panel);
    sizeY = new QDoubleSpinBox(panel);
    sizeZ = new QDoubleSpinBox(panel);
    rotX = new QDoubleSpinBox(panel);
    rotY = new QDoubleSpinBox(panel);
    rotZ = new QDoubleSpinBox(panel);

    for (QDoubleSpinBox* s : { posX, posY, posZ, sizeX, sizeY, sizeZ })
    {
        s->setRange(-100000.0, 100000.0);
        s->setSingleStep(1.0);
        s->setDecimals(3);
        s->setKeyboardTracking(false);
        s->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        s->setAccelerated(true);
    }

    for (QDoubleSpinBox* s : { rotX, rotY, rotZ })
    {
        s->setRange(-360.0, 360.0);
        s->setSingleStep(15.0);
        s->setDecimals(1);
        s->setKeyboardTracking(false);
        s->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        s->setAccelerated(true);
        s->setWrapping(true);
    }

    form->addRow("Position", EditorWidgetUtils::MakeXYZRow(panel, "X", posX, "Y", posY, "Z", posZ));
    form->addRow("Scale",    EditorWidgetUtils::MakeXYZRow(panel, "X", sizeX, "Y", sizeY, "Z", sizeZ));
    rotationRow = EditorWidgetUtils::MakeXYZRow(panel, "X", rotX, "Y", rotY, "Z", rotZ);
    form->addRow("Rotation", rotationRow);
    rotationRow->setVisible(false);

    auto connectSpin = [this](QDoubleSpinBox* s)
    {
        QObject::connect(s, &QDoubleSpinBox::editingFinished, [this]() { Apply(); });
        QObject::connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), [this](double) { Apply(); });
    };

    for (QDoubleSpinBox* s : { posX, posY, posZ, sizeX, sizeY, sizeZ, rotX, rotY, rotZ })
        connectSpin(s);

    return panel;
}

void GridTransformEditor::Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument*)
{
    const auto& gt = reg.Get<ecs::GridTransformComponent>(e);

    posX->setValue(static_cast<double>(gt.origin.x));
    posY->setValue(static_cast<double>(gt.origin.y));
    posZ->setValue(static_cast<double>(gt.origin.z));

    sizeX->setValue(static_cast<double>(gt.size.x));
    sizeY->setValue(static_cast<double>(gt.size.y));
    sizeZ->setValue(static_cast<double>(gt.size.z));

    const bool isGameObject = reg.Has<ecs::GameObjectComponent>(e);
    rotationRow->setVisible(isGameObject);

    rotX->setValue(static_cast<double>(gt.rotation.x));
    rotY->setValue(static_cast<double>(gt.rotation.y));
    rotZ->setValue(static_cast<double>(gt.rotation.z));
}

void GridTransformEditor::Clear()
{
    posX->setValue(0.0);
    posY->setValue(0.0);
    posZ->setValue(0.0);
    sizeX->setValue(1.0);
    sizeY->setValue(1.0);
    sizeZ->setValue(1.0);
    rotX->setValue(0.0);
    rotY->setValue(0.0);
    rotZ->setValue(0.0);
    rotationRow->setVisible(false);
}

void GridTransformEditor::Apply()
{
    if (inRefresh || !document)
        return;

    const QUuid id = document->GetSelection();
    if (id.isNull())
        return;

    ecs::Entity e = document->GetRegistry().FindByUuid(id);
    if (e == ecs::NullEntity)
        return;

    auto& gt = document->GetRegistry().Get<ecs::GridTransformComponent>(e);
    gt.origin = Vec3f{ static_cast<float>(posX->value()), static_cast<float>(posY->value()), static_cast<float>(posZ->value()) };
    gt.size = Vec3f{ ClampMinF(static_cast<float>(sizeX->value())), ClampMinF(static_cast<float>(sizeY->value())), ClampMinF(static_cast<float>(sizeZ->value())) };
    gt.rotation = Vec3f{ static_cast<float>(rotX->value()), static_cast<float>(rotY->value()), static_cast<float>(rotZ->value()) };

    document->NotifyChanged();
}
