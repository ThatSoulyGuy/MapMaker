#ifndef RENDERABLE_HPP
#define RENDERABLE_HPP

#include <QMatrix4x4>
#include <QOpenGLFunctions_3_3_Core>

class Camera;

class Renderable
{

public:

    virtual ~Renderable() = default;
    virtual void Render(QOpenGLFunctions_3_3_Core*, const QMatrix4x4&, const Camera&) const = 0;
};

#endif
