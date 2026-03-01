#ifndef SELECTIONOUTLINE_HPP
#define SELECTIONOUTLINE_HPP

#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QVector3D>
#include <QVector4D>
#include <memory>
#include "rendering/Camera.hpp"

class SelectionOutline : protected QOpenGLFunctions_3_3_Core
{

public:

    SelectionOutline();
    ~SelectionOutline();

    void Initialize();
    void SetLines(const QVector<QVector3D>& positions);
    void SetColor(const QVector4D& c) { color = c; }
    void Render(const Camera& camera);

private:

    QOpenGLVertexArrayObject vertexArrayObject;
    QOpenGLBuffer vertexBuffer;

    std::shared_ptr<QOpenGLShaderProgram> shader;

    QVector4D color{0.1f, 0.5f, 1.0f, 1.0f};
    int lineVertexCount{0};
};

#endif
