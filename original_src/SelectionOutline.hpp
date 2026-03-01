#ifndef SELECTIONOUTLINE_HPP
#define SELECTIONOUTLINE_HPP

#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QVector3D>
#include <memory>
#include "Camera.hpp"

class SelectionOutline : protected QOpenGLFunctions_3_3_Core
{

public:

    SelectionOutline();
    ~SelectionOutline();

    void Initialize();
    void SetLines(const QVector<QVector3D>& positions);
    void Render(const Camera& camera);

private:

    QOpenGLVertexArrayObject vertexArrayObject;
    QOpenGLBuffer vertexBuffer;

    std::shared_ptr<QOpenGLShaderProgram> shader;

    int lineVertexCount{0};
};

#endif
