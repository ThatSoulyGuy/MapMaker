#ifndef SCENE_HPP
#define SCENE_HPP

#include <memory>
#include "rendering/SceneNode.hpp"

class Scene
{

public:

    Scene();

    SceneNode& GetRoot()
    {
        return *root;
    }

    const SceneNode& GetRoot() const
    {
        return *root;
    }

    void Render(QOpenGLFunctions_3_3_Core*, const Camera&);

private:

    std::unique_ptr<SceneNode> root;

};

#endif
