#ifndef MESHRENDERABLE_HPP
#define MESHRENDERABLE_HPP

#include <memory>
#include <QVector3D>
#include <QOpenGLShaderProgram>
#include "rendering/Renderable.hpp"
#include "rendering/Mesh.hpp"

class MeshRenderable : public Renderable
{

public:

    MeshRenderable(std::shared_ptr<Mesh>, std::shared_ptr<QOpenGLShaderProgram>, const QVector3D&);
    void Render(QOpenGLFunctions_3_3_Core*, const QMatrix4x4&, const Camera&) const override;

    void SetTexture(GLuint texId) { textureId = texId; }

private:

    std::shared_ptr<Mesh> mesh;
    std::shared_ptr<QOpenGLShaderProgram> shader;

    QVector3D baseColor;
    GLuint textureId{0};
};

#endif
