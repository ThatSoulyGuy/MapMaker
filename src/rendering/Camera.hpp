#ifndef CAMERA_HPP
#define CAMERA_HPP

#include <QMatrix4x4>
#include <QVector3D>

class Camera
{

public:

    Camera() = default;

    void SetPerspective(float fovYDegrees, float aspect, float nearPlane, float farPlane);
    void SetLookAt(const QVector3D& eye, const QVector3D& target, const QVector3D& up);
    void ResizeViewport(int width, int height);

    const QMatrix4x4& GetProjectionMatrix() const
    {
        return projection;
    }

    const QMatrix4x4& GetViewMatrix() const
    {
        return view;
    }

    QVector3D GetPosition() const
    {
        return eye;
    }

    QVector3D GetTarget() const
    {
        return target;
    }

private:

    void RebuildView();

    QVector3D eye{0.0f, 0.0f, 5.0f};
    QVector3D target{0.0f, 0.0f, 0.0f};
    QVector3D up{0.0f, 1.0f, 0.0f};
    QMatrix4x4 projection{};
    QMatrix4x4 view{};

    float fovY{60.0f};
    float aspect{1.0f};
    float nearPlane{0.1f};
    float farPlane{1000.0f};
};

#endif
