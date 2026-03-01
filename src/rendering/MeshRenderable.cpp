#include "rendering/MeshRenderable.hpp"
#include "rendering/Camera.hpp"

MeshRenderable::MeshRenderable(std::shared_ptr<Mesh> meshValue, std::shared_ptr<QOpenGLShaderProgram> shaderValue, const QVector3D& baseColorValue) : mesh(std::move(meshValue)), shader(std::move(shaderValue)), baseColor(baseColorValue) {}

void MeshRenderable::Render(QOpenGLFunctions_3_3_Core* gl, const QMatrix4x4& modelMatrix, const Camera& camera) const
{
    shader->bind();

    shader->setUniformValue("uView", camera.GetViewMatrix());
    shader->setUniformValue("uProj", camera.GetProjectionMatrix());

    QMatrix4x4 model;
    model.setToIdentity();

    shader->setUniformValue("uModel", model);
    shader->setUniformValue("uColor", baseColor);

    const bool useTex = textureId != 0;

    shader->setUniformValue("uUseTexture", useTex);

    if (useTex)
    {
        gl->glActiveTexture(GL_TEXTURE0);
        gl->glBindTexture(GL_TEXTURE_2D, textureId);

        shader->setUniformValue("uTex", 0);
    }

    mesh->Draw();

    if (useTex)
        gl->glBindTexture(GL_TEXTURE_2D, 0);

    shader->release();
}
