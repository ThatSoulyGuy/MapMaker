#ifndef PROPERTYEDITORWIDGET_HPP
#define PROPERTYEDITORWIDGET_HPP

#include <QWidget>
#include <QGroupBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QRadioButton>
#include <QComboBox>
#include <QPushButton>
#include "MapDocument.hpp"

class PropertyEditorWidget : public QWidget
{
    Q_OBJECT

public:

    explicit PropertyEditorWidget(QWidget* parent = nullptr);
    void SetDocument(MapDocument* doc);

private:

    void Refresh();
    void ApplyEdits();
    void ApplyName();
    void ApplySlopeEdits();
    void SyncTextureUiFromMaterial(const TextureSettings& s);

    MapDocument* document{nullptr};

    QLineEdit* nameEdit{nullptr};
    QGroupBox* panel{nullptr};
    QFormLayout* form{nullptr};

    QSpinBox* posX{nullptr};
    QSpinBox* posY{nullptr};
    QSpinBox* posZ{nullptr};
    QSpinBox* sizeX{nullptr};
    QSpinBox* sizeY{nullptr};
    QSpinBox* sizeZ{nullptr};

    QGroupBox* slopePanel{nullptr};
    QComboBox* slopeDirection{nullptr};
    QDoubleSpinBox* slopeHeightStart{nullptr};
    QDoubleSpinBox* slopeHeightEnd{nullptr};

    QGroupBox* texturePanel = nullptr;
    QRadioButton* texTest = nullptr;
    QRadioButton* texCustom = nullptr;
    QLineEdit* texPath = nullptr;
    QPushButton* texBrowse = nullptr;
    QComboBox* wrapS = nullptr;
    QComboBox* wrapT = nullptr;
    QComboBox* minFilter = nullptr;
    QComboBox* magFilter = nullptr;

    bool inRefresh{false};
};

#endif
