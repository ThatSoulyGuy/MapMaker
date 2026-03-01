#include "rendering/GridAndAxes.hpp"
#include "core/GridConstants.hpp"
#include <cmath>

GridAndAxes::GridAndAxes() : gridVertexBuffer(QOpenGLBuffer::VertexBuffer), axesVertexBuffer(QOpenGLBuffer::VertexBuffer) {}
GridAndAxes::~GridAndAxes() {}

void GridAndAxes::Initialize()
{
    initializeOpenGLFunctions();

    shader = std::make_shared<QOpenGLShaderProgram>();

    const char* vs =
        R"(
            #version 330 core
            layout(location=0) in vec3 aPosition;
            layout(location=1) in vec4 aColor;
            uniform mat4 uView;
            uniform mat4 uProj;
            out vec4 vColor;
            void main(){
                vColor = aColor;
                gl_Position = uProj * uView * vec4(aPosition, 1.0);
            }
        )";

    const char* fs =
        R"(
            #version 330 core
            in vec4 vColor;
            uniform float uAlphaMul;
            out vec4 FragColor;
            void main(){
                FragColor = vec4(vColor.rgb, vColor.a * uAlphaMul);
            }
        )";

    shader->addShaderFromSourceCode(QOpenGLShader::Vertex,   vs);
    shader->addShaderFromSourceCode(QOpenGLShader::Fragment, fs);
    shader->link();

    gridVertexArrayObject.create();
    axesVertexArrayObject.create();

    {
        QOpenGLVertexArrayObject::Binder bindGrid(&gridVertexArrayObject);

        gridVertexBuffer.create();
        gridVertexBuffer.bind();
        gridVertexBuffer.setUsagePattern(QOpenGLBuffer::StaticDraw);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(LineVertex)), reinterpret_cast<void*>(offsetof(LineVertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(LineVertex)), reinterpret_cast<void*>(offsetof(LineVertex, color)));
    }

    {
        QOpenGLVertexArrayObject::Binder bindAxes(&axesVertexArrayObject);

        axesVertexBuffer.create();
        axesVertexBuffer.bind();
        axesVertexBuffer.setUsagePattern(QOpenGLBuffer::StaticDraw);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(LineVertex)), reinterpret_cast<void*>(offsetof(LineVertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(LineVertex)), reinterpret_cast<void*>(offsetof(LineVertex, color)));
    }
}

void GridAndAxes::Build(int halfExtentCells, int majorEveryCells, float gridYOffset, float axisLengthUnits)
{
    QVector<LineVertex> gridVertices;

    gridVertices.reserve(static_cast<qsizetype>((halfExtentCells * 4 + 2) * 2));

    const float y = gridYOffset;
    const float half = static_cast<float>(halfExtentCells) * GRID_SIZE;

    const QVector4D minorCol(0.28f, 0.31f, 0.36f, 0.40f);
    const QVector4D majorCol(0.36f, 0.40f, 0.46f, 0.85f);

    for (int cz = -halfExtentCells; cz <= halfExtentCells; ++cz)
    {
        const float z = static_cast<float>(cz) * GRID_SIZE;
        const bool major = (majorEveryCells > 0) && (cz % majorEveryCells == 0);
        const QVector4D col = major ? majorCol : minorCol;

        gridVertices.push_back({ QVector3D(-half, y,  z), col });
        gridVertices.push_back({ QVector3D( +half, y,  z), col });
    }

    for (int cx = -halfExtentCells; cx <= halfExtentCells; ++cx)
    {
        const float x = static_cast<float>(cx) * GRID_SIZE;
        const bool major = (majorEveryCells > 0) && (cx % majorEveryCells == 0);
        const QVector4D col = major ? majorCol : minorCol;

        gridVertices.push_back({ QVector3D( x, y, -half), col });
        gridVertices.push_back({ QVector3D( x, y, +half), col });
    }

    {
        QOpenGLVertexArrayObject::Binder bindGrid(&gridVertexArrayObject);

        gridVertexBuffer.bind();
        gridVertexBuffer.allocate(gridVertices.constData(), gridVertices.size() * static_cast<int>(sizeof(LineVertex)));
        gridVertexCount = static_cast<GLsizei>(gridVertices.size());
    }

    QVector<LineVertex> axesVertices;
    axesVertices.reserve(6);

    const QVector4D red(1.0f, 0.1f, 0.1f, 1.0f);
    const QVector4D green(0.1f, 1.0f, 0.1f, 1.0f);
    const QVector4D blue(0.1f, 0.4f, 1.0f, 1.0f);

    const float L = axisLengthUnits;

    axesVertices.push_back({ QVector3D(-L, 0.0f, 0.0f), red });
    axesVertices.push_back({ QVector3D( +L, 0.0f, 0.0f), red });

    axesVertices.push_back({ QVector3D(0.0f, -L, 0.0f), green });
    axesVertices.push_back({ QVector3D(0.0f, +L, 0.0f), green });

    axesVertices.push_back({ QVector3D(0.0f, 0.0f, -L), blue });
    axesVertices.push_back({ QVector3D(0.0f, 0.0f, +L), blue });

    {
        QOpenGLVertexArrayObject::Binder bindAxes(&axesVertexArrayObject);

        axesVertexBuffer.bind();
        axesVertexBuffer.allocate(axesVertices.constData(), axesVertices.size() * static_cast<int>(sizeof(LineVertex)));
        axesVertexCount = static_cast<GLsizei>(axesVertices.size());
    }
}

void GridAndAxes::RenderGrid(const Camera& camera)
{
    if (gridVertexCount <= 0)
        return;

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader->bind();
    shader->setUniformValue("uView", camera.GetViewMatrix());
    shader->setUniformValue("uProj", camera.GetProjectionMatrix());
    shader->setUniformValue("uAlphaMul", 1.0f);

    QOpenGLVertexArrayObject::Binder bindGrid(&gridVertexArrayObject);
    glDrawArrays(GL_LINES, 0, gridVertexCount);

    shader->release();

    glDisable(GL_BLEND);
}

void GridAndAxes::RenderAxes(const Camera& camera)
{
    if (axesVertexCount <= 0)
        return;

    QOpenGLVertexArrayObject::Binder bindAxes(&axesVertexArrayObject);

    shader->bind();
    shader->setUniformValue("uView", camera.GetViewMatrix());
    shader->setUniformValue("uProj", camera.GetProjectionMatrix());

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    shader->setUniformValue("uAlphaMul", 1.0f);
    glDrawArrays(GL_LINES, 0, axesVertexCount);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    shader->setUniformValue("uAlphaMul", 0.35f);
    glDrawArrays(GL_LINES, 0, axesVertexCount);

    shader->release();

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
