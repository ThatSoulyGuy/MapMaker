#include "rendering/Scene.hpp"
#include "rendering/Camera.hpp"

Scene::Scene() : root(std::make_unique<SceneNode>()) {}

void Scene::Render(QOpenGLFunctions_3_3_Core* gl, const Camera& camera)
{
    QMatrix4x4 identity;

    identity.setToIdentity();

    root->Render(gl, camera, identity);
}
