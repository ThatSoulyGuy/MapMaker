#ifndef UVEDITORDIALOG_HPP
#define UVEDITORDIALOG_HPP

#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include "document/MapDocument.hpp"

class UvEditorDialog : public QDialog
{
    Q_OBJECT

public:

    explicit UvEditorDialog(MapDocument* doc, QWidget* parent = nullptr);

private slots:

    void Refresh();
    void ApplyX();
    void ApplyY();
    void ApplyZ();
    void ResetX();
    void ResetY();
    void ResetZ();

private:

    struct UiAxis
    {
        QDoubleSpinBox* su{nullptr};
        QDoubleSpinBox* sv{nullptr};
        QDoubleSpinBox* ou{nullptr};
        QDoubleSpinBox* ov{nullptr};

        QPushButton* reset{nullptr};
    };

    UiAxis buildAxisUi(const QString& title, QVBoxLayout* parent, std::function<void()> onApply, std::function<void()> onReset);

    void readAxis(const UvTransform& t, UiAxis& ui);
    UvTransform collectAxis(const UiAxis& ui);

    MapDocument* document{nullptr};

    bool inRefresh{false};

    UiAxis xUi, yUi, zUi;
};

#endif
