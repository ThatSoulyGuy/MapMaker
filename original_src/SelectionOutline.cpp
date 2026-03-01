#include "SelectionOutline.hpp"

SelectionOutline::SelectionOutline() : vertexBuffer(QOpenGLBuffer::VertexBuffer) {}
SelectionOutline::~SelectionOutline() {}

void SelectionOutline::Initialize()
{
    initializeOpenGLFunctions();

    shader = std::make_shared<QOpenGLShaderProgram>();

    const char* vs =
        R"(#version 330 core
           layout(location=0) in vec3 aPosition;
           uniform mat4 uView;
           uniform mat4 uProj;
           void main(){ gl_Position = uProj * uView * vec4(aPosition,1.0); })";

    const char* fs =
        R"(#version 330 core
           out vec4 FragColor;
           uniform vec4 uColor;
           uniform float uDashPixels;
           void main(){
               float m = mod(gl_FragCoord.x + gl_FragCoord.y, uDashPixels * 2.0);
               if (m < uDashPixels * 0.9) discard; // dotted look
               FragColor = uColor;
           })";

    shader->addShaderFromSourceCode(QOpenGLShader::Vertex, vs);
    shader->addShaderFromSourceCode(QOpenGLShader::Fragment, fs);
    shader->link();

    vertexArrayObject.create();
    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&vertexArrayObject);

    vertexBuffer.create();
    vertexBuffer.bind();
    vertexBuffer.setUsagePattern(QOpenGLBuffer::DynamicDraw);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(QVector3D), reinterpret_cast<void*>(0));
}

void SelectionOutline::SetLines(const QVector<QVector3D>& positions)
{
    if (!vertexArrayObject.isCreated())
        return;

    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&vertexArrayObject);

    vertexBuffer.bind();
    vertexBuffer.allocate(positions.constData(), positions.size() * static_cast<int>(sizeof(QVector3D)));

    lineVertexCount = positions.size();
}

void SelectionOutline::Render(const Camera& camera)
{
    if (lineVertexCount <= 0)
        return;

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader->bind();
    shader->setUniformValue("uView", camera.GetViewMatrix());
    shader->setUniformValue("uProj", camera.GetProjectionMatrix());
    shader->setUniformValue("uColor", QVector4D(0.1f, 0.5f, 1.0f, 1.0f));
    shader->setUniformValue("uDashPixels", 4.0f);

    QOpenGLVertexArrayObject::Binder bindVertexArrayObject(&vertexArrayObject);
    glDrawArrays(GL_LINES, 0, lineVertexCount);

    shader->release();

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
