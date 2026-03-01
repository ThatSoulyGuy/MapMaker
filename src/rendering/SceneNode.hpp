#ifndef SCENENODE_HPP
#define SCENENODE_HPP

#include <memory>
#include <vector>
#include "rendering/Transform.hpp"
#include "rendering/Renderable.hpp"

class Camera;

class SceneNode
{

public:

    SceneNode() = default;

    Transform& GetTransform() { return transform; }
    const Transform& GetTransform() const { return transform; }

    void SetRenderable(std::unique_ptr<Renderable> value) { renderable = std::move(value); }
    void AddChild(std::unique_ptr<SceneNode> node) { children.push_back(std::move(node)); }

    void Render(QOpenGLFunctions_3_3_Core*, const Camera&, const QMatrix4x4&);

private:

    Transform transform{};

    std::unique_ptr<Renderable> renderable{};
    std::vector<std::unique_ptr<SceneNode>> children{};
};

#endif
