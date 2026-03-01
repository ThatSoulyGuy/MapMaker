#pragma once

#include <QWidget>
#include <QString>
#include "ecs/Registry.hpp"

class MapDocument;

class IComponentEditor
{
public:
    virtual ~IComponentEditor() = default;

    virtual QString DisplayName() const = 0;
    virtual int Order() const = 0;

    virtual bool AppliesTo(const ecs::Registry& reg, ecs::Entity e) const = 0;

    virtual QWidget* CreateWidget(QWidget* parent) = 0;

    virtual void Refresh(const ecs::Registry& reg, ecs::Entity e, MapDocument* doc) = 0;
    virtual void Clear() = 0;

    virtual void SetDocument(MapDocument* doc) = 0;
};
