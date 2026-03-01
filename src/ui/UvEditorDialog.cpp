#include "ui/UvEditorDialog.hpp"
#include <QLabel>

static QDoubleSpinBox* mkSpin(QWidget* parent, double min, double max, double step, int prec, double val)
{
    auto* s = new QDoubleSpinBox(parent);

    s->setRange(min, max);
    s->setSingleStep(step);
    s->setDecimals(prec);
    s->setKeyboardTracking(true);
    s->setValue(val);

    return s;
}

UvEditorDialog::UvEditorDialog(MapDocument* doc, QWidget* parent) : QDialog(parent), document(doc)
{
    setWindowTitle("UV Editor");
    setModal(false);

    auto* outer = new QVBoxLayout(this);

    xUi = buildAxisUi("X Faces (+/-X)", outer, [this]{ ApplyX(); }, [this]{ ResetX(); });
    yUi = buildAxisUi("Y Faces (+/-Y)", outer, [this]{ ApplyY(); }, [this]{ ResetY(); });
    zUi = buildAxisUi("Z Faces (+/-Z)", outer, [this]{ ApplyZ(); }, [this]{ ResetZ(); });

    auto* btnClose = new QPushButton("Close", this);
    btnClose->setAutoDefault(false);
    btnClose->setDefault(false);

    outer->addWidget(btnClose, 0, Qt::AlignRight);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::close);

    if (document)
    {
        connect(document, &MapDocument::SelectionChanged, this, &UvEditorDialog::Refresh);
        connect(document, &MapDocument::DocumentChanged,  this, &UvEditorDialog::Refresh);
    }

    Refresh();
}

UvEditorDialog::UiAxis UvEditorDialog::buildAxisUi(const QString& title, QVBoxLayout* parent, std::function<void()> onApply, std::function<void()> onReset)
{
    UiAxis ui;

    auto* box  = new QGroupBox(title, this);
    auto* form = new QFormLayout(box);

    ui.su = mkSpin(box, 0.01, 100.0, 0.01, 3, 1.0);
    ui.sv = mkSpin(box, 0.01, 100.0, 0.01, 3, 1.0);
    ui.ou = mkSpin(box, -1000.0, 1000.0, 0.1, 3, 0.0);
    ui.ov = mkSpin(box, -1000.0, 1000.0, 0.1, 3, 0.0);

    auto* rowS = new QWidget(box);
    auto* hS = new QHBoxLayout(rowS);

    hS->setContentsMargins(0,0,0,0);
    hS->addWidget(new QLabel("Scale U", rowS)); hS->addWidget(ui.su,1);
    hS->addSpacing(8);
    hS->addWidget(new QLabel("V", rowS));       hS->addWidget(ui.sv,1);

    auto* rowO = new QWidget(box);
    auto* hO = new QHBoxLayout(rowO);

    hO->setContentsMargins(0,0,0,0);
    hO->addWidget(new QLabel("Offset U", rowO)); hO->addWidget(ui.ou,1);
    hO->addSpacing(8);
    hO->addWidget(new QLabel("V", rowO));        hO->addWidget(ui.ov,1);

    ui.reset = new QPushButton("Reset", box);
    form->addRow(rowS);
    form->addRow(rowO);
    form->addRow(ui.reset);
    parent->addWidget(box);

    auto connectSpin = [this, onApply](QDoubleSpinBox* s)
    {
        connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, onApply](double){ if (!inRefresh) onApply(); });

        connect(s, &QDoubleSpinBox::editingFinished, this, [this, onApply](){ if (!inRefresh) onApply(); });
    };

    connectSpin(ui.su);
    connectSpin(ui.sv);
    connectSpin(ui.ou);
    connectSpin(ui.ov);

    connect(ui.reset, &QPushButton::clicked, this, onReset);

    return ui;
}

void UvEditorDialog::readAxis(const UvTransform& t, UiAxis& ui)
{
    inRefresh = true;

    ui.su->setValue(t.scale.x());
    ui.sv->setValue(t.scale.y());
    ui.ou->setValue(t.offset.x());
    ui.ov->setValue(t.offset.y());

    inRefresh = false;
}

UvTransform UvEditorDialog::collectAxis(const UiAxis& ui)
{
    UvTransform t;

    t.scale = QVector2D(float(ui.su->value()), float(ui.sv->value()));
    t.offset = QVector2D(float(ui.ou->value()), float(ui.ov->value()));

    return t;
}

void UvEditorDialog::Refresh()
{
    if (!document)
        return;

    const QUuid sel = document->GetSelection();
    ecs::Entity e = document->GetRegistry().FindByUuid(sel);

    const bool enabled = (e != ecs::NullEntity && document->GetRegistry().Has<ecs::UvComponent>(e));

    for (QDoubleSpinBox* s : { xUi.su, xUi.sv, xUi.ou, xUi.ov, yUi.su, yUi.sv, yUi.ou, yUi.ov, zUi.su, zUi.sv, zUi.ou, zUi.ov })
        s->setEnabled(enabled);

    if (!enabled)
        return;

    const auto& uv = document->GetRegistry().Get<ecs::UvComponent>(e);
    readAxis(uv.uvX, xUi);
    readAxis(uv.uvY, yUi);
    readAxis(uv.uvZ, zUi);
}

void UvEditorDialog::ApplyX()
{
    if (inRefresh || !document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    document->SetEntityUvX(sel, collectAxis(xUi));
}
void UvEditorDialog::ApplyY()
{
    if (inRefresh || !document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    document->SetEntityUvY(sel, collectAxis(yUi));
}
void UvEditorDialog::ApplyZ()
{
    if (inRefresh || !document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    document->SetEntityUvZ(sel, collectAxis(zUi));
}

void UvEditorDialog::ResetX()
{
    if (!document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    document->SetEntityUvX(sel, UvTransform{});
}

void UvEditorDialog::ResetY()
{
    if (!document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    document->SetEntityUvY(sel, UvTransform{});
}

void UvEditorDialog::ResetZ()
{
    if (!document)
        return;

    const QUuid sel = document->GetSelection();

    if (sel.isNull())
        return;

    document->SetEntityUvZ(sel, UvTransform{});
}
