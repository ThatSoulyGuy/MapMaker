#include "rendering/SceneNode.hpp"
#include "rendering/Camera.hpp"

void SceneNode::Render(QOpenGLFunctions_3_3_Core* gl, const Camera& camera, const QMatrix4x4& parentMatrix)
{
    const QMatrix4x4 modelMatrix = parentMatrix * transform.GetMatrix();

    if (renderable)
        renderable->Render(gl, modelMatrix, camera);

    for (const auto& child : children)
        child->Render(gl, camera, modelMatrix);
}
