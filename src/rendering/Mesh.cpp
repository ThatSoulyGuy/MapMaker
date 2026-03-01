#include "rendering/Mesh.hpp"
#include <cstddef>

Mesh::Mesh() : vertexBuffer(QOpenGLBuffer::VertexBuffer), indexBuffer(QOpenGLBuffer::IndexBuffer) {}
Mesh::~Mesh() {}

void Mesh::Initialize(const GeometryData& geometry)
{
    initializeOpenGLFunctions();

    if (!vertexArrayObject.create())
        return;

    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&vertexArrayObject);

    if (!vertexBuffer.create())
        return;

    vertexBuffer.bind();
    vertexBuffer.allocate(geometry.vertices.constData(), geometry.vertices.size() * static_cast<int>(sizeof(Vertex)));

    if (!indexBuffer.create())
        return;

    indexBuffer.bind();
    indexBuffer.allocate(geometry.indices.constData(), geometry.indices.size() * static_cast<int>(sizeof(std::uint32_t)));

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(Vertex)), reinterpret_cast<void*>(offsetof(Vertex, position)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(Vertex)), reinterpret_cast<void*>(offsetof(Vertex, normal)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(Vertex)), reinterpret_cast<void*>(offsetof(Vertex, texcoord)));

    indexCount = static_cast<GLsizei>(geometry.indices.size());
}

void Mesh::Draw() const
{
    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(const_cast<QOpenGLVertexArrayObject*>(&vertexArrayObject));
    const_cast<Mesh*>(this)->glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
}
