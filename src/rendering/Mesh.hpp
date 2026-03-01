#ifndef MESH_HPP
#define MESH_HPP

#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLBuffer>
#include "rendering/Geometry.hpp"

class Mesh : protected QOpenGLFunctions_3_3_Core
{

public:

    Mesh();
    ~Mesh();

    void Initialize(const GeometryData& geometry);
    void Draw() const;

private:

    QOpenGLVertexArrayObject vertexArrayObject;
    QOpenGLBuffer vertexBuffer;
    QOpenGLBuffer indexBuffer;
    GLsizei indexCount{0};

};

#endif
