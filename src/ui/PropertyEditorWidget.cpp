#include "ui/PropertyEditorWidget.hpp"
#include "document/MapDocument.hpp"
#include "ui/editors/NameEditor.hpp"
#include "ui/editors/GridTransformEditor.hpp"
#include "ui/editors/SlopeEditor.hpp"
#include "ui/editors/MaterialEditor.hpp"
#include "ui/editors/GameObjectEditor.hpp"
#include "ui/editors/LightEditor.hpp"

PropertyEditorWidget::PropertyEditorWidget(QWidget* parent) : QWidget(parent)
{
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    rootLayout->addWidget(scrollArea);

    scrollContent = new QWidget(scrollArea);
    outerLayout = new QVBoxLayout(scrollContent);
    outerLayout->setContentsMargins(6, 6, 6, 6);
    outerLayout->setSpacing(6);

    auto addEditor = [this](std::unique_ptr<IComponentEditor> ed)
    {
        QWidget* w = ed->CreateWidget(scrollContent);
        w->setVisible(false);
        outerLayout->addWidget(w);
        editors.push_back({ std::move(ed), w });
    };

    addEditor(std::make_unique<NameEditor>(inRefresh));
    addEditor(std::make_unique<GameObjectEditor>(inRefresh));
    addEditor(std::make_unique<LightEditor>(inRefresh));
    addEditor(std::make_unique<GridTransformEditor>(inRefresh));
    addEditor(std::make_unique<SlopeEditor>(inRefresh));

    auto matEd = std::make_unique<MaterialEditor>(inRefresh);
    materialEditor = matEd.get();
    addEditor(std::move(matEd));

    outerLayout->addStretch(1);
    scrollArea->setWidget(scrollContent);
}

void PropertyEditorWidget::SetDocument(MapDocument* doc)
{
    document = doc;

    for (auto& slot : editors)
        slot.editor->SetDocument(doc);

    if (document)
    {
        connect(document, &MapDocument::DocumentChanged, this, [this]() { Refresh(); });
        connect(document, &MapDocument::SelectionChanged, this, [this]() { Refresh(); });
        connect(document, &MapDocument::MaterialChanged, this, [this](int matId, const TextureSettings& s)
        {
            materialEditor->OnMaterialChanged(matId, s);
        });
    }

    Refresh();
}

void PropertyEditorWidget::Refresh()
{
    inRefresh = true;

    if (!document || document->GetSelection().isNull())
    {
        for (auto& slot : editors)
        {
            slot.editor->Clear();
            slot.widget->setVisible(false);
        }

        inRefresh = false;
        return;
    }

    const auto& reg = document->GetRegistry();
    ecs::Entity e = reg.FindByUuid(document->GetSelection());

    if (e == ecs::NullEntity)
    {
        for (auto& slot : editors)
        {
            slot.editor->Clear();
            slot.widget->setVisible(false);
        }

        inRefresh = false;
        return;
    }

    for (auto& slot : editors)
    {
        if (slot.editor->AppliesTo(reg, e))
        {
            slot.widget->setVisible(true);
            slot.editor->Refresh(reg, e, document);
        }
        else
        {
            slot.widget->setVisible(false);
            slot.editor->Clear();
        }
    }

    inRefresh = false;
}
