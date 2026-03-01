#include "ui/editors/MaterialEditor.hpp"
#include "document/MapDocument.hpp"
#include "document/MaterialStore.hpp"
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QFileDialog>
#include <QSignalBlocker>

MaterialEditor::MaterialEditor(bool& inRefreshRef)
    : inRefresh(inRefreshRef)
{
}

bool MaterialEditor::AppliesTo(const ecs::Registry& reg, ecs::Entity e) const
{
    return reg.Has<ecs::MaterialRefComponent>(e);
}

MaterialEditor::SlotRow MaterialEditor::MakeSlotRow(QFormLayout* form, const QString& label, QWidget* parent)
{
    SlotRow row;

    auto* w = new QWidget(parent);
    auto* lay = new QHBoxLayout(w);
    lay->setContentsMargins(0, 0, 0, 0);

    row.path = new QLineEdit(w);
    row.path->setReadOnly(true);
    row.path->setPlaceholderText("(none)");

    row.browse = new QPushButton("...", w);
    row.browse->setFixedWidth(30);

    row.clear = new QPushButton("X", w);
    row.clear->setFixedWidth(24);

    lay->addWidget(row.path, 1);
    lay->addWidget(row.browse);
    lay->addWidget(row.clear);

    form->addRow(label, w);

    QObject::connect(row.browse, &QPushButton::clicked, [this, row]()
    {
        QString fn = QFileDialog::getOpenFileName(row.browse, "Choose Texture", QString(),
            "Images (*.png *.jpg *.jpeg *.tga *.bmp)");
        if (!fn.isEmpty())
        {
            row.path->setText(fn);
            ApplyMaterialUi();
        }
    });

    QObject::connect(row.clear, &QPushButton::clicked, [this, row]()
    {
        row.path->clear();
        ApplyMaterialUi();
    });

    return row;
}

QWidget* MaterialEditor::CreateWidget(QWidget* parent)
{
    texturePanel = new QGroupBox("Material", parent);
    auto* form = new QFormLayout(texturePanel);

    // --- Base Color Section ---
    form->addRow(new QLabel("<b>Base Color</b>", texturePanel));

    texTest = new QRadioButton("UV Test Grid", texturePanel);
    texCustom = new QRadioButton("Custom Image", texturePanel);
    texTest->setChecked(true);

    auto* modeRow = new QWidget(texturePanel);
    auto* modeL = new QHBoxLayout(modeRow);
    modeL->setContentsMargins(0, 0, 0, 0);
    modeL->addWidget(texTest);
    modeL->addWidget(texCustom);
    modeL->addStretch(1);
    form->addRow(modeRow);

    auto* pathRow = new QWidget(texturePanel);
    auto* pathL = new QHBoxLayout(pathRow);
    pathL->setContentsMargins(0, 0, 0, 0);
    texPath = new QLineEdit(pathRow);
    texPath->setReadOnly(true);
    texBrowse = new QPushButton("Browse...", pathRow);
    pathL->addWidget(texPath, 1);
    pathL->addWidget(texBrowse);
    form->addRow("Image", pathRow);

    wrapS = new QComboBox(texturePanel);
    wrapT = new QComboBox(texturePanel);
    for (auto s : { "Repeat", "ClampToEdge" })
    {
        wrapS->addItem(s);
        wrapT->addItem(s);
    }

    minFilter = new QComboBox(texturePanel);
    magFilter = new QComboBox(texturePanel);
    minFilter->addItems({ "Nearest", "Linear", "Linear Mipmap" });
    magFilter->addItems({ "Nearest", "Linear" });

    auto* wrapRow = new QWidget(texturePanel);
    auto* wrapLay = new QHBoxLayout(wrapRow);
    wrapLay->setContentsMargins(0, 0, 0, 0);
    wrapLay->addWidget(new QLabel("Wrap S", wrapRow));
    wrapLay->addWidget(wrapS);
    wrapLay->addSpacing(8);
    wrapLay->addWidget(new QLabel("Wrap T", wrapRow));
    wrapLay->addWidget(wrapT);
    form->addRow(wrapRow);

    auto* filtRow = new QWidget(texturePanel);
    auto* filtLay = new QHBoxLayout(filtRow);
    filtLay->setContentsMargins(0, 0, 0, 0);
    filtLay->addWidget(new QLabel("Min Filter", filtRow));
    filtLay->addWidget(minFilter);
    filtLay->addSpacing(8);
    filtLay->addWidget(new QLabel("Mag Filter", filtRow));
    filtLay->addWidget(magFilter);
    form->addRow(filtRow);

    // --- Helper to create a scalar spin box ---
    auto MakeSpin = [&](QFormLayout* f, const QString& label, double min, double max,
                        double step, double val) -> QDoubleSpinBox*
    {
        auto* spin = new QDoubleSpinBox(texturePanel);
        spin->setRange(min, max);
        spin->setSingleStep(step);
        spin->setDecimals(3);
        spin->setValue(val);
        f->addRow(label, spin);
        QObject::connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged),
                         [this](double) { ApplyMaterialUi(); });
        return spin;
    };

    // --- Normal Map ---
    form->addRow(new QLabel("<b>Normal Map</b>", texturePanel));
    normalSlot = MakeSlotRow(form, "Map", texturePanel);
    normalStrengthSpin = MakeSpin(form, "Strength", 0.0, 10.0, 0.05, 1.0);

    // --- PBR ---
    form->addRow(new QLabel("<b>PBR</b>", texturePanel));
    roughnessSlot = MakeSlotRow(form, "Roughness Map", texturePanel);
    roughnessSpin = MakeSpin(form, "Roughness", 0.0, 1.0, 0.01, 0.5);
    metallicSlot = MakeSlotRow(form, "Metallic Map", texturePanel);
    metallicSpin = MakeSpin(form, "Metallic", 0.0, 1.0, 0.01, 0.0);

    // --- Specular ---
    form->addRow(new QLabel("<b>Specular</b>", texturePanel));
    specularSlot = MakeSlotRow(form, "Map", texturePanel);
    specularStrengthSpin = MakeSpin(form, "Strength", 0.0, 10.0, 0.05, 0.5);

    // --- Detail ---
    form->addRow(new QLabel("<b>Detail</b>", texturePanel));
    detailAlbedoSlot = MakeSlotRow(form, "Albedo Map", texturePanel);
    detailNormalSlot = MakeSlotRow(form, "Normal Map", texturePanel);
    detailScaleSpin = MakeSpin(form, "Scale", 0.01, 100.0, 0.1, 1.0);

    // --- Emission ---
    form->addRow(new QLabel("<b>Emission</b>", texturePanel));
    emissionSlot = MakeSlotRow(form, "Map", texturePanel);
    emissionStrengthSpin = MakeSpin(form, "Strength", 0.0, 100.0, 0.1, 1.0);

    // --- AO ---
    form->addRow(new QLabel("<b>Ambient Occlusion</b>", texturePanel));
    aoSlot = MakeSlotRow(form, "Map", texturePanel);
    aoStrengthSpin = MakeSpin(form, "Strength", 0.0, 10.0, 0.05, 1.0);

    // --- Base color change signals ---
    QObject::connect(texTest, &QRadioButton::toggled, [this](bool on)
    {
        texBrowse->setEnabled(!on);
        ApplyMaterialUi();
    });

    QObject::connect(texCustom, &QRadioButton::toggled, [this](bool)
    {
        texBrowse->setEnabled(texCustom->isChecked());
        ApplyMaterialUi();
    });

    QObject::connect(texBrowse, &QPushButton::clicked, [this]()
    {
        QString fn = QFileDialog::getOpenFileName(texBrowse, "Choose Texture", QString(),
            "Images (*.png *.jpg *.jpeg *.tga *.bmp)");
        if (!fn.isEmpty())
        {
            texPath->setText(fn);
            if (texCustom->isChecked())
                ApplyMaterialUi();
        }
    });

    for (QComboBox* cb : { wrapS, wrapT, minFilter, magFilter })
        QObject::connect(cb, qOverload<int>(&QComboBox::currentIndexChanged),
                         [this](int) { ApplyMaterialUi(); });

    return texturePanel;
}

void MaterialEditor::Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc)
{
    const int matId = reg.Get<ecs::MaterialRefComponent>(e).materialId;
    const Material& m = doc->GetMaterial(matId);
    SyncFromMaterial(m);
}

void MaterialEditor::Clear()
{
    QSignalBlocker b1(texTest), b2(texCustom), b3(wrapS), b4(wrapT), b5(minFilter), b6(magFilter);

    texTest->setChecked(true);
    texCustom->setChecked(false);
    texPath->clear();
    texBrowse->setEnabled(false);
    wrapS->setCurrentIndex(0);
    wrapT->setCurrentIndex(0);
    minFilter->setCurrentIndex(1);
    magFilter->setCurrentIndex(1);

    auto ClearSlot = [](SlotRow& row)
    {
        row.path->clear();
    };

    ClearSlot(normalSlot);
    ClearSlot(roughnessSlot);
    ClearSlot(metallicSlot);
    ClearSlot(specularSlot);
    ClearSlot(detailAlbedoSlot);
    ClearSlot(detailNormalSlot);
    ClearSlot(emissionSlot);
    ClearSlot(aoSlot);

    normalStrengthSpin->setValue(1.0);
    roughnessSpin->setValue(0.5);
    metallicSpin->setValue(0.0);
    specularStrengthSpin->setValue(0.5);
    detailScaleSpin->setValue(1.0);
    emissionStrengthSpin->setValue(1.0);
    aoStrengthSpin->setValue(1.0);
}

void MaterialEditor::OnMaterialChanged(int matId, const TextureSettings& s)
{
    if (!document)
        return;

    const auto& reg = document->GetRegistry();
    ecs::Entity e = reg.FindByUuid(document->GetSelection());

    if (e == ecs::NullEntity)
        return;

    if (reg.Get<ecs::MaterialRefComponent>(e).materialId != matId)
        return;

    const Material& m = document->GetMaterial(matId);
    SyncFromMaterial(m);
}

void MaterialEditor::SyncFromMaterial(const Material& m)
{
    QSignalBlocker b1(texTest), b2(texCustom), b3(wrapS), b4(wrapT), b5(minFilter), b6(magFilter);

    // Base color
    texTest->setChecked(m.tex.useTestTexture);
    texCustom->setChecked(!m.tex.useTestTexture);
    texPath->setText(m.tex.customPath);
    texBrowse->setEnabled(!m.tex.useTestTexture);

    wrapS->setCurrentIndex(m.tex.wrapS == GlConst::REPEAT ? 0 : 1);
    wrapT->setCurrentIndex(m.tex.wrapT == GlConst::REPEAT ? 0 : 1);

    int minIdx = 1;
    if (m.tex.minFilter == GlConst::NEAREST)
        minIdx = 0;
    else if (m.tex.minFilter == GlConst::LINEAR_MIPMAP_LINEAR)
        minIdx = 2;

    minFilter->setCurrentIndex(minIdx);
    magFilter->setCurrentIndex(m.tex.magFilter == GlConst::NEAREST ? 0 : 1);

    // Additional slots
    auto SyncSlot = [](SlotRow& row, const TextureSlot& ts)
    {
        row.path->setText(ts.path);
    };

    SyncSlot(normalSlot, m.normalMap);
    SyncSlot(roughnessSlot, m.roughnessMap);
    SyncSlot(metallicSlot, m.metallicMap);
    SyncSlot(specularSlot, m.specularMap);
    SyncSlot(detailAlbedoSlot, m.detailAlbedoMap);
    SyncSlot(detailNormalSlot, m.detailNormalMap);
    SyncSlot(emissionSlot, m.emissionMap);
    SyncSlot(aoSlot, m.aoMap);

    // Block spin signals during sync
    QSignalBlocker s1(normalStrengthSpin), s2(roughnessSpin), s3(metallicSpin);
    QSignalBlocker s4(specularStrengthSpin), s5(detailScaleSpin);
    QSignalBlocker s7(emissionStrengthSpin), s8(aoStrengthSpin);

    normalStrengthSpin->setValue(static_cast<double>(m.normalStrength));
    roughnessSpin->setValue(static_cast<double>(m.roughness));
    metallicSpin->setValue(static_cast<double>(m.metallic));
    specularStrengthSpin->setValue(static_cast<double>(m.specularStrength));
    detailScaleSpin->setValue(static_cast<double>(m.detailScale));
    emissionStrengthSpin->setValue(static_cast<double>(m.emissionStrength));
    aoStrengthSpin->setValue(static_cast<double>(m.aoStrength));
}

void MaterialEditor::ApplyMaterialUi()
{
    if (inRefresh || !document)
        return;

    const QUuid sel = document->GetSelection();
    if (sel.isNull())
        return;

    auto& reg = document->GetRegistry();
    ecs::Entity e = reg.FindByUuid(sel);
    if (e == ecs::NullEntity)
        return;

    int matId = reg.Get<ecs::MaterialRefComponent>(e).materialId;

    // Clone-on-write: if multiple entities share this material, clone it
    int users = 0;
    for (ecs::Entity ent : reg.Alive())
    {
        if (reg.Has<ecs::MaterialRefComponent>(ent) &&
            reg.Get<ecs::MaterialRefComponent>(ent).materialId == matId)
            ++users;
    }

    if (users > 1)
    {
        int newMat = document->CloneMaterial(matId);
        reg.Get<ecs::MaterialRefComponent>(e).materialId = newMat;
        document->NotifyChanged();
        matId = newMat;
    }

    // Read full material and update from UI
    Material m = document->GetMaterial(matId);

    // Base color
    m.tex.useTestTexture = texTest->isChecked();
    m.tex.customPath = texCustom->isChecked() ? texPath->text().trimmed() : QString();

    auto wrapToGl = [](const QString& w) { return (w == "Repeat") ? GlConst::REPEAT : GlConst::CLAMP_TO_EDGE; };
    auto minToGl = [](const QString& f)
    {
        if (f == "Nearest")
            return GlConst::NEAREST;
        if (f == "Linear Mipmap")
            return GlConst::LINEAR_MIPMAP_LINEAR;
        return GlConst::LINEAR;
    };
    auto magToGl = [](const QString& f) { return (f == "Nearest") ? GlConst::NEAREST : GlConst::LINEAR; };

    m.tex.wrapS = wrapToGl(wrapS->currentText());
    m.tex.wrapT = wrapToGl(wrapT->currentText());
    m.tex.minFilter = minToGl(minFilter->currentText());
    m.tex.magFilter = magToGl(magFilter->currentText());

    // Additional slots
    auto ReadSlot = [](const SlotRow& row) -> TextureSlot
    {
        TextureSlot ts;
        ts.path = row.path->text().trimmed();
        return ts;
    };

    m.normalMap       = ReadSlot(normalSlot);
    m.roughnessMap    = ReadSlot(roughnessSlot);
    m.metallicMap     = ReadSlot(metallicSlot);
    m.specularMap     = ReadSlot(specularSlot);
    m.detailAlbedoMap = ReadSlot(detailAlbedoSlot);
    m.detailNormalMap = ReadSlot(detailNormalSlot);
    m.emissionMap     = ReadSlot(emissionSlot);
    m.aoMap           = ReadSlot(aoSlot);

    // Scalars
    m.normalStrength   = static_cast<float>(normalStrengthSpin->value());
    m.roughness        = static_cast<float>(roughnessSpin->value());
    m.metallic         = static_cast<float>(metallicSpin->value());
    m.specularStrength = static_cast<float>(specularStrengthSpin->value());
    m.detailScale      = static_cast<float>(detailScaleSpin->value());
    m.emissionStrength = static_cast<float>(emissionStrengthSpin->value());
    m.aoStrength       = static_cast<float>(aoStrengthSpin->value());

    document->SetMaterial(matId, m);
}
