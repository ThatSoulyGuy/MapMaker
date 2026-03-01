#ifndef GRIDANDAXES_HPP
#define GRIDANDAXES_HPP

#include <memory>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QVector>
#include <QVector3D>
#include <QVector4D>
#include "rendering/Camera.hpp"

struct LineVertex
{
    QVector3D position;
    QVector4D color;
};

class GridAndAxes : protected QOpenGLFunctions_3_3_Core
{

public:

    GridAndAxes();
    ~GridAndAxes();

    void Initialize();
    void Build(int halfExtentCells, int majorEveryCells, float gridYOffset, float axisLengthUnits);

    void RenderGrid(const Camera& camera);
    void RenderAxes(const Camera& camera);

private:

    std::shared_ptr<QOpenGLShaderProgram> shader;

    QOpenGLVertexArrayObject gridVertexArrayObject;
    QOpenGLBuffer gridVertexBuffer;
    GLsizei gridVertexCount{0};

    QOpenGLVertexArrayObject axesVertexArrayObject;
    QOpenGLBuffer axesVertexBuffer;
    GLsizei axesVertexCount{0};
};

#endif
