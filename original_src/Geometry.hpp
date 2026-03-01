#ifndef GEOMETRY_HPP
#define GEOMETRY_HPP

#include <QVector>
#include <QVector3D>
#include <QVector2D>
#include <cstdint>

struct Vertex
{
    QVector3D position;
    QVector3D normal;
    QVector2D texcoord;
};

struct GeometryData
{
    QVector<Vertex> vertices;
    QVector<std::uint32_t> indices;
};

#endif
