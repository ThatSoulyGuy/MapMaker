#include "ui/editors/SlopeEditor.hpp"
#include "document/MapDocument.hpp"
#include <QFormLayout>
#include <algorithm>

SlopeEditor::SlopeEditor(bool& inRefreshRef)
    : inRefresh(inRefreshRef)
{
}

bool SlopeEditor::AppliesTo(const ecs::Registry& reg, ecs::Entity e) const
{
    return reg.Has<ecs::SlopeComponent>(e);
}

static int AxisIndexOf(SlopeDirection d)
{
    switch (d)
    {
    case SlopeDirection::POSITIVE_X: case SlopeDirection::NEGATIVE_X: return 0;
    case SlopeDirection::POSITIVE_Y: case SlopeDirection::NEGATIVE_Y: return 1;
    case SlopeDirection::POSITIVE_Z: case SlopeDirection::NEGATIVE_Z: return 2;
    }
    return 1;
}

struct AxisEntry { const char* label; SlopeDirection dir; };

static constexpr int kAxisEntryCount = 6;
static const AxisEntry kAllAxes[kAxisEntryCount] = {
    {"+X", SlopeDirection::POSITIVE_X},
    {"-X", SlopeDirection::NEGATIVE_X},
    {"+Y", SlopeDirection::POSITIVE_Y},
    {"-Y", SlopeDirection::NEGATIVE_Y},
    {"+Z", SlopeDirection::POSITIVE_Z},
    {"-Z", SlopeDirection::NEGATIVE_Z},
};

static void PopulateAxisCombo(QComboBox* combo)
{
    for (int i = 0; i < kAxisEntryCount; ++i)
        combo->addItem(kAllAxes[i].label, static_cast<int>(kAllAxes[i].dir));
}

// Populate sweep combo excluding entries on the same axis as heightDir
static void PopulateSweepCombo(QComboBox* combo, SlopeDirection heightDir, SlopeDirection currentSweep)
{
    const int excludeAxis = AxisIndexOf(heightDir);

    combo->blockSignals(true);
    combo->clear();

    int selectIdx = 0;
    for (int i = 0; i < kAxisEntryCount; ++i)
    {
        if (AxisIndexOf(kAllAxes[i].dir) == excludeAxis)
            continue;
        combo->addItem(kAllAxes[i].label, static_cast<int>(kAllAxes[i].dir));
        if (kAllAxes[i].dir == currentSweep)
            selectIdx = combo->count() - 1;
    }

    combo->setCurrentIndex(selectIdx);
    combo->blockSignals(false);
}

static void SetComboToDirection(QComboBox* combo, SlopeDirection dir)
{
    for (int i = 0; i < combo->count(); ++i)
    {
        if (combo->itemData(i).toInt() == static_cast<int>(dir))
        {
            combo->setCurrentIndex(i);
            return;
        }
    }
}

static SlopeDirection CurrentDir(QComboBox* combo)
{
    return static_cast<SlopeDirection>(combo->currentData().toInt());
}

static float SizeAlongAxis(const ecs::GridTransformComponent& gt, SlopeDirection dir)
{
    switch (dir)
    {
    case SlopeDirection::POSITIVE_X: case SlopeDirection::NEGATIVE_X: return gt.size.x;
    case SlopeDirection::POSITIVE_Y: case SlopeDirection::NEGATIVE_Y: return gt.size.y;
    case SlopeDirection::POSITIVE_Z: case SlopeDirection::NEGATIVE_Z: return gt.size.z;
    }
    return gt.size.y;
}

// Pick a default sweep axis that's on a different axis than the height
static SlopeDirection DefaultSweepFor(SlopeDirection heightDir)
{
    switch (AxisIndexOf(heightDir))
    {
    case 0: return SlopeDirection::POSITIVE_Z;
    case 1: return SlopeDirection::POSITIVE_Z;
    case 2: return SlopeDirection::POSITIVE_X;
    }
    return SlopeDirection::POSITIVE_Z;
}

QWidget* SlopeEditor::CreateWidget(QWidget* parent)
{
    auto* panel = new QGroupBox("Slope", parent);
    auto* form = new QFormLayout(panel);

    slopeHeightAxis = new QComboBox(panel);
    slopeSweepAxis = new QComboBox(panel);
    PopulateAxisCombo(slopeHeightAxis);
    PopulateSweepCombo(slopeSweepAxis, SlopeDirection::POSITIVE_Y, SlopeDirection::POSITIVE_Z);

    form->addRow("Height Axis", slopeHeightAxis);
    form->addRow("Sweep Axis", slopeSweepAxis);

    slopeHeightStart = new QDoubleSpinBox(panel);
    slopeHeightEnd = new QDoubleSpinBox(panel);

    for (QDoubleSpinBox* s : { slopeHeightStart, slopeHeightEnd })
    {
        s->setRange(0.0, 100.0);
        s->setSingleStep(0.1);
        s->setDecimals(2);
        s->setKeyboardTracking(false);
        s->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        s->setAccelerated(true);
    }

    form->addRow("Start Height", slopeHeightStart);
    form->addRow("End Height", slopeHeightEnd);

    // When height axis changes, rebuild sweep combo to exclude the same axis
    QObject::connect(slopeHeightAxis, qOverload<int>(&QComboBox::currentIndexChanged), [this](int) {
        SlopeDirection hDir = CurrentDir(slopeHeightAxis);
        SlopeDirection sDir = CurrentDir(slopeSweepAxis);
        // If current sweep is on the same axis, pick a valid default
        if (AxisIndexOf(sDir) == AxisIndexOf(hDir))
            sDir = DefaultSweepFor(hDir);
        PopulateSweepCombo(slopeSweepAxis, hDir, sDir);
        Apply();
    });
    QObject::connect(slopeSweepAxis, qOverload<int>(&QComboBox::currentIndexChanged), [this](int) { Apply(); });
    QObject::connect(slopeHeightStart, qOverload<double>(&QDoubleSpinBox::valueChanged), [this](double) { Apply(); });
    QObject::connect(slopeHeightEnd, qOverload<double>(&QDoubleSpinBox::valueChanged), [this](double) { Apply(); });

    return panel;
}

void SlopeEditor::Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument*)
{
    const auto& slope = reg.Get<ecs::SlopeComponent>(e);

    SetComboToDirection(slopeHeightAxis, slope.heightAxis);
    PopulateSweepCombo(slopeSweepAxis, slope.heightAxis, slope.sweepAxis);

    const auto& gt = reg.Get<ecs::GridTransformComponent>(e);
    const float maxH = SizeAlongAxis(gt, slope.heightAxis);
    slopeHeightStart->setMaximum(maxH);
    slopeHeightEnd->setMaximum(maxH);
    slopeHeightStart->setValue(slope.heightStart);
    slopeHeightEnd->setValue(slope.heightEnd);
}

void SlopeEditor::Clear()
{
    SetComboToDirection(slopeHeightAxis, SlopeDirection::POSITIVE_Y);
    PopulateSweepCombo(slopeSweepAxis, SlopeDirection::POSITIVE_Y, SlopeDirection::POSITIVE_Z);
    slopeHeightStart->setValue(0.0);
    slopeHeightEnd->setValue(0.0);
}

void SlopeEditor::Apply()
{
    if (inRefresh || !document)
        return;

    const QUuid id = document->GetSelection();
    if (id.isNull())
        return;

    ecs::Entity e = document->GetRegistry().FindByUuid(id);
    if (e == ecs::NullEntity || !document->GetRegistry().Has<ecs::SlopeComponent>(e))
        return;

    auto& slope = document->GetRegistry().Get<ecs::SlopeComponent>(e);
    slope.heightAxis = CurrentDir(slopeHeightAxis);
    slope.sweepAxis = CurrentDir(slopeSweepAxis);

    const auto& gt = document->GetRegistry().Get<ecs::GridTransformComponent>(e);
    const float maxH = SizeAlongAxis(gt, slope.heightAxis);
    slope.heightStart = std::max(0.0f, std::min(static_cast<float>(slopeHeightStart->value()), maxH));
    slope.heightEnd   = std::max(0.0f, std::min(static_cast<float>(slopeHeightEnd->value()), maxH));

    document->NotifyChanged();
}
