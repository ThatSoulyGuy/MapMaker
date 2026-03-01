#include "PropertyEditorWidget.hpp"
#include "Snapping.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QFileDialog>

namespace
{
    QWidget* MakeXYZRow(QWidget* parent, const QString& xLabel, QSpinBox* x, const QString& yLabel, QSpinBox* y, const QString& zLabel, QSpinBox* z)
    {
        auto* row = new QWidget(parent);
        auto* h = new QHBoxLayout(row);

        h->setContentsMargins(0, 0, 0, 0);

        auto add = [&](const QString& labelText, QSpinBox* box)
        {
            auto* label = new QLabel(labelText, row);

            label->setMinimumWidth(14);

            h->addWidget(label);
            h->addWidget(box, 1);
        };

        add(xLabel, x);
        add(yLabel, y);
        add(zLabel, z);

        return row;
    }
}

PropertyEditorWidget::PropertyEditorWidget(QWidget* parent) : QWidget(parent)
{
    auto* outer = new QVBoxLayout(this);

    outer->setContentsMargins(6, 6, 6, 6);
    outer->setSpacing(6);
    auto* nameRow = new QWidget(this);
    auto* nameLayout = new QHBoxLayout(nameRow);

    nameLayout->setContentsMargins(0, 0, 0, 0);

    auto* nameLabel = new QLabel("Name", nameRow);

    nameEdit = new QLineEdit(nameRow);
    nameLayout->addWidget(nameLabel);
    nameLayout->addWidget(nameEdit, 1);

    outer->addWidget(nameRow);

    panel = new QGroupBox("Transform", this);
    form = new QFormLayout(panel);

    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    panel->setLayout(form);
    outer->addWidget(panel);

    posX = new QSpinBox(panel);
    posY = new QSpinBox(panel);
    posZ = new QSpinBox(panel);
    sizeX = new QSpinBox(panel);
    sizeY = new QSpinBox(panel);
    sizeZ = new QSpinBox(panel);

    for (QSpinBox* s : { posX, posY, posZ, sizeX, sizeY, sizeZ })
    {
        s->setRange(-100000, 100000);
        s->setSingleStep(1);
        s->setKeyboardTracking(false);
        s->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        s->setAccelerated(true);
    }

    QWidget* positionRow = MakeXYZRow(panel, "X", posX, "Y", posY, "Z", posZ);
    QWidget* scaleRow = MakeXYZRow(panel, "X", sizeX, "Y", sizeY, "Z", sizeZ);

    form->addRow("Position", positionRow);
    form->addRow("Scale",    scaleRow);

    auto connectSpin = [this](QSpinBox* s)
    {
        connect(s, &QSpinBox::editingFinished, this, [this](){ ApplyEdits(); });
        connect(s, qOverload<int>(&QSpinBox::valueChanged), this, [this](int){ ApplyEdits(); });
    };

    for (QSpinBox* s : { posX, posY, posZ, sizeX, sizeY, sizeZ })
        connectSpin(s);

    connect(nameEdit, &QLineEdit::editingFinished, this, [this](){ ApplyName(); });

    slopePanel = new QGroupBox("Slope", this);
    auto* slopeForm = new QFormLayout(slopePanel);

    slopeDirection = new QComboBox(slopePanel);
    slopeDirection->addItem("+Y (Rise toward +Z)", static_cast<int>(SlopeDirection::POSITIVE_Y));
    slopeDirection->addItem("-Y (Rise toward -Z)", static_cast<int>(SlopeDirection::NEGATIVE_Y));
    slopeDirection->addItem("+X (Rise toward +X)", static_cast<int>(SlopeDirection::POSITIVE_X));
    slopeDirection->addItem("-X (Rise toward -X)", static_cast<int>(SlopeDirection::NEGATIVE_X));
    slopeDirection->addItem("+Z (Rise toward +Z)", static_cast<int>(SlopeDirection::POSITIVE_Z));
    slopeDirection->addItem("-Z (Rise toward -Z)", static_cast<int>(SlopeDirection::NEGATIVE_Z));

    slopeForm->addRow("Direction", slopeDirection);

    slopeHeightStart = new QDoubleSpinBox(slopePanel);
    slopeHeightEnd = new QDoubleSpinBox(slopePanel);

    for (QDoubleSpinBox* s : { slopeHeightStart, slopeHeightEnd })
    {
        s->setRange(0.0, 100.0);
        s->setSingleStep(0.1);
        s->setDecimals(2);
        s->setKeyboardTracking(false);
        s->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        s->setAccelerated(true);
    }

    slopeForm->addRow("Start Height", slopeHeightStart);
    slopeForm->addRow("End Height", slopeHeightEnd);

    connect(slopeDirection, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int){ if (!inRefresh) ApplySlopeEdits(); });
    connect(slopeHeightStart, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double){ if (!inRefresh) ApplySlopeEdits(); });
    connect(slopeHeightEnd, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double){ if (!inRefresh) ApplySlopeEdits(); });

    outer->addWidget(slopePanel);

    texturePanel = new QGroupBox("Texture", this);
    auto* texForm = new QFormLayout(texturePanel);

    texTest = new QRadioButton("UV Test Grid", texturePanel);
    texCustom = new QRadioButton("Custom Image", texturePanel);
    texTest->setChecked(true);

    auto* modeRow = new QWidget(texturePanel);
    auto* modeL = new QHBoxLayout(modeRow);

    modeL->setContentsMargins(0,0,0,0);
    modeL->addWidget(texTest);
    modeL->addWidget(texCustom);
    modeL->addStretch(1);

    texForm->addRow(modeRow);

    auto* pathRow = new QWidget(texturePanel);
    auto* pathL = new QHBoxLayout(pathRow);

    pathL->setContentsMargins(0,0,0,0);
    texPath = new QLineEdit(pathRow); texPath->setReadOnly(true);
    texBrowse = new QPushButton("Browse...", pathRow);
    pathL->addWidget(texPath, 1);
    pathL->addWidget(texBrowse);

    texForm->addRow("Image", pathRow);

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

    wrapLay->setContentsMargins(0,0,0,0);
    wrapLay->addWidget(new QLabel("Wrap S", wrapRow));
    wrapLay->addWidget(wrapS);
    wrapLay->addSpacing(8);
    wrapLay->addWidget(new QLabel("Wrap T", wrapRow));
    wrapLay->addWidget(wrapT);
    texForm->addRow(wrapRow);

    auto* filtRow = new QWidget(texturePanel);
    auto* filtLay = new QHBoxLayout(filtRow);

    filtLay->setContentsMargins(0,0,0,0);
    filtLay->addWidget(new QLabel("Min Filter", filtRow));
    filtLay->addWidget(minFilter);
    filtLay->addSpacing(8);
    filtLay->addWidget(new QLabel("Mag Filter", filtRow));
    filtLay->addWidget(magFilter);

    texForm->addRow(filtRow);

    outer->addWidget(texturePanel);

    outer->addStretch(1);

    auto applyTextureUi = [this]()
    {
        if (!document) return;

        const QUuid sel = document->GetSelection();
        const Cube* c = sel.isNull() ? nullptr : document->FindCube(sel);

        if (!c)
            return;

        int matId = c->materialId;
        int users = 0;

        for (const Cube& cc : document->GetCubes())
        {
            if (cc.materialId == matId)
                ++users;
        }

        if (users > 1) {
            int newMat = document->CloneMaterial(matId);
            document->SetCubeMaterial(sel, newMat);
            matId = newMat;
        }

        TextureSettings s = document->GetMaterialTextureSettings(matId);

        s.useTestTexture = texTest->isChecked();
        s.customPath = texCustom->isChecked() ? texPath->text().trimmed() : QString();

        auto wrapToGl = [](const QString& w){ return (w == "Repeat") ? GL_REPEAT : GL_CLAMP_TO_EDGE; };
        auto minToGl = [](const QString& f)
        {
            if (f == "Nearest")
                return GL_NEAREST;

            if (f == "Linear Mipmap")
                return GL_LINEAR_MIPMAP_LINEAR;

            return GL_LINEAR;
        };

        auto magToGl = [](const QString& f){ return (f == "Nearest") ? GL_NEAREST : GL_LINEAR; };

        s.wrapS = wrapToGl(wrapS->currentText());
        s.wrapT = wrapToGl(wrapT->currentText());
        s.minFilter = minToGl(minFilter->currentText());
        s.magFilter = magToGl(magFilter->currentText());

        document->SetMaterialTextureSettings(matId, s);
    };

    connect(texTest, &QRadioButton::toggled, this, [this, applyTextureUi](bool on)
    {
        texBrowse->setEnabled(!on);
        applyTextureUi();
    });

    connect(texCustom, &QRadioButton::toggled, this, [this, applyTextureUi](bool)
    {
        texBrowse->setEnabled(texCustom->isChecked());
        applyTextureUi();
    });

    connect(texBrowse, &QPushButton::clicked, this, [this, applyTextureUi]()
    {
        QString fn = QFileDialog::getOpenFileName(this, "Choose Texture", QString(), "Images (*.png *.jpg *.jpeg *.tga *.bmp)");

        if (!fn.isEmpty())
        {
            texPath->setText(fn);
            if (texCustom->isChecked()) applyTextureUi();
        }
    });

    if (document)
    {
        connect(document, &MapDocument::SelectionChanged, this, [this]()
        {
            const Cube* c = document->FindCube(document->GetSelection());
            if (!c) return;
            const auto& s = document->GetMaterialTextureSettings(c->materialId);

            QSignalBlocker b1(texTest), b2(texCustom), b3(wrapS), b4(wrapT), b5(minFilter), b6(magFilter);

            texTest->setChecked(s.useTestTexture);
            texCustom->setChecked(!s.useTestTexture);
            texPath->setText(s.customPath);
            texBrowse->setEnabled(!s.useTestTexture);

            auto glToWrap = [](int w){ return (w == GL_REPEAT) ? "Repeat" : "ClampToEdge"; };
            auto glToMin  = [](int f){ if (f == GL_NEAREST) return "Nearest"; if (f == GL_LINEAR_MIPMAP_LINEAR) return "Linear Mipmap"; return "Linear"; };
            auto glToMag  = [](int f){ return (f == GL_NEAREST) ? "Nearest" : "Linear"; };

            wrapS->setCurrentText(glToWrap(s.wrapS));
            wrapT->setCurrentText(glToWrap(s.wrapT));
            minFilter->setCurrentText(glToMin(s.minFilter));
            magFilter->setCurrentText(glToMag(s.magFilter));
        });

        connect(document, &MapDocument::MaterialChanged, this, [this](int matId, const TextureSettings& s)
        {
            const Cube* c = document->FindCube(document->GetSelection());
            if (!c || c->materialId != matId) return;

            QSignalBlocker b1(texTest), b2(texCustom), b3(wrapS), b4(wrapT), b5(minFilter), b6(magFilter);

            texTest->setChecked(s.useTestTexture);
            texCustom->setChecked(!s.useTestTexture);
            texPath->setText(s.customPath);
            texBrowse->setEnabled(!s.useTestTexture);

            auto glToWrap = [](int w){ return (w == GL_REPEAT) ? "Repeat" : "ClampToEdge"; };
            auto glToMin  = [](int f){ if (f == GL_NEAREST) return "Nearest"; if (f == GL_LINEAR_MIPMAP_LINEAR) return "Linear Mipmap"; return "Linear"; };
            auto glToMag  = [](int f){ return (f == GL_NEAREST) ? "Nearest" : "Linear"; };

            wrapS->setCurrentText(glToWrap(s.wrapS));
            wrapT->setCurrentText(glToWrap(s.wrapT));
            minFilter->setCurrentText(glToMin(s.minFilter));
            magFilter->setCurrentText(glToMag(s.magFilter));
        });
    }

    for (QComboBox* cb : { wrapS, wrapT, minFilter, magFilter })
        connect(cb, qOverload<int>(&QComboBox::currentIndexChanged), this, [applyTextureUi](int){ applyTextureUi(); });

    Refresh();
}

void PropertyEditorWidget::SetDocument(MapDocument* doc)
{
    document = doc;

    if (document)
    {
        connect(document, &MapDocument::SelectionChanged, this, [this](){ Refresh(); });
        connect(document, &MapDocument::DocumentChanged, this, [this](){ Refresh(); });

        connect(document, &MapDocument::MaterialChanged, this, [this](int matId, const TextureSettings& s)
        {
            const Cube* c = document->FindCube(document->GetSelection());

            if (!c)
                return;

            if (c->materialId != matId)
                return;

            SyncTextureUiFromMaterial(s);
        });
    }

    Refresh();
}

void PropertyEditorWidget::ApplyName()
{
    if (inRefresh || !document)
        return;

    const QUuid id = document->GetSelection();

    if (id.isNull())
        return;

    const QString newName = nameEdit->text().trimmed();

    if (!newName.isEmpty())
        document->SetCubeName(id, newName);
}

void PropertyEditorWidget::ApplyEdits()
{
    if (inRefresh || !document)
        return;

    const QUuid id = document->GetSelection();

    if (id.isNull())
        return;

    Grid3i origin{ posX->value(), posY->value(), posZ->value() };
    Grid3i size  { ClampMin1(sizeX->value()), ClampMin1(sizeY->value()), ClampMin1(sizeZ->value()) };

    document->SetCubeOrigin(id, origin);
    document->SetCubeSize(id, size);
}

void PropertyEditorWidget::Refresh()
{
    inRefresh = true;

    const bool hasSelection = document && !document->GetSelection().isNull();

    nameEdit->setEnabled(hasSelection);
    panel->setEnabled(hasSelection);
    slopePanel->setEnabled(hasSelection);
    texturePanel->setEnabled(hasSelection);

    if (!hasSelection)
    {
        nameEdit->setText(QString());

        posX->setValue(0);
        posY->setValue(0);
        posZ->setValue(0);
        sizeX->setValue(1);
        sizeY->setValue(1);
        sizeZ->setValue(1);

        slopePanel->setVisible(false);

        QSignalBlocker b1(texTest), b2(texCustom), b3(wrapS), b4(wrapT), b5(minFilter), b6(magFilter);

        texTest->setChecked(true);
        texCustom->setChecked(false);
        texPath->clear();
        texBrowse->setEnabled(false);
        wrapS->setCurrentIndex(0);
        wrapT->setCurrentIndex(0);
        minFilter->setCurrentIndex(1);
        magFilter->setCurrentIndex(1);

        inRefresh = false;

        return;
    }

    const Cube* c = document->FindCube(document->GetSelection());

    if (c)
    {
        nameEdit->setText(c->name);

        posX->setValue(c->origin.x);
        posY->setValue(c->origin.y);
        posZ->setValue(c->origin.z);

        sizeX->setValue(c->size.x);
        sizeY->setValue(c->size.y);
        sizeZ->setValue(c->size.z);

        // Show/hide slope panel based on shape type
        const bool isSlope = (c->shape == ShapeType::SLOPE);
        slopePanel->setVisible(isSlope);

        if (isSlope)
        {
            // Set slope direction
            for (int i = 0; i < slopeDirection->count(); ++i)
            {
                if (slopeDirection->itemData(i).toInt() == static_cast<int>(c->slopeDir))
                {
                    slopeDirection->setCurrentIndex(i);
                    break;
                }
            }

            // Set slope heights
            slopeHeightStart->setMaximum(c->size.y);
            slopeHeightEnd->setMaximum(c->size.y);
            slopeHeightStart->setValue(c->slopeHeightStart);
            slopeHeightEnd->setValue(c->slopeHeightEnd);
        }

        const TextureSettings& s = document->GetMaterialTextureSettings(c->materialId);
        SyncTextureUiFromMaterial(s);
    }

    inRefresh = false;
}

void PropertyEditorWidget::SyncTextureUiFromMaterial(const TextureSettings& s)
{
    QSignalBlocker b1(texTest), b2(texCustom), b3(wrapS), b4(wrapT), b5(minFilter), b6(magFilter);

    texTest->setChecked(s.useTestTexture);
    texCustom->setChecked(!s.useTestTexture);
    texPath->setText(s.customPath);
    texBrowse->setEnabled(!s.useTestTexture);

    wrapS->setCurrentIndex(s.wrapS == GL_REPEAT ? 0 : 1);
    wrapT->setCurrentIndex(s.wrapT == GL_REPEAT ? 0 : 1);

    int minIdx = 1;

    if (s.minFilter == GL_NEAREST)
        minIdx = 0;
    else if (s.minFilter == GL_LINEAR_MIPMAP_LINEAR)
        minIdx = 2;

    minFilter->setCurrentIndex(minIdx);
    magFilter->setCurrentIndex(s.magFilter == GL_NEAREST ? 0 : 1);
}


void PropertyEditorWidget::ApplySlopeEdits()
{
    if (!document || inRefresh)
        return;

    const QUuid id = document->GetSelection();

    if (id.isNull())
        return;

    const Cube* c = document->FindCube(id);

    if (!c || c->shape != ShapeType::SLOPE)
        return;

    const SlopeDirection dir = static_cast<SlopeDirection>(slopeDirection->currentData().toInt());
    const float startHeight = static_cast<float>(slopeHeightStart->value());
    const float endHeight = static_cast<float>(slopeHeightEnd->value());

    document->SetSlopeDirection(id, dir);
    document->SetSlopeHeights(id, startHeight, endHeight);
}
