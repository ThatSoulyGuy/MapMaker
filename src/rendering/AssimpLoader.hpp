#pragma once

#include "rendering/Geometry.hpp"
#include <QString>
#include <QVector>
#include <QVector3D>
#include <QImage>

struct LoadedMeshGroup
{
    GeometryData geometry;
    QImage baseColorTexture;
};

struct LoadedModel
{
    QVector<LoadedMeshGroup> groups;
    QVector3D aabbMin;
    QVector3D aabbMax;
    bool valid{false};
};

LoadedModel LoadModelFromFile(const QString& filePath);
