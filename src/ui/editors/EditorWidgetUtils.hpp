#pragma once

#include <QWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QDoubleSpinBox>

namespace EditorWidgetUtils
{

inline QWidget* MakeXYZRow(QWidget* parent, const QString& xLabel, QSpinBox* x,
                           const QString& yLabel, QSpinBox* y,
                           const QString& zLabel, QSpinBox* z)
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

inline QWidget* MakeXYZRow(QWidget* parent, const QString& xLabel, QDoubleSpinBox* x,
                           const QString& yLabel, QDoubleSpinBox* y,
                           const QString& zLabel, QDoubleSpinBox* z)
{
    auto* row = new QWidget(parent);
    auto* h = new QHBoxLayout(row);

    h->setContentsMargins(0, 0, 0, 0);

    auto add = [&](const QString& labelText, QDoubleSpinBox* box)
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

} // namespace EditorWidgetUtils
