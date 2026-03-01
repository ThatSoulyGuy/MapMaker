#include "rendering/Camera.hpp"

void Camera::SetPerspective(float fovYDegrees, float aspectRatio, float nearValue, float farValue)
{
    fovY = fovYDegrees;
    aspect = aspectRatio;
    nearPlane = nearValue;
    farPlane = farValue;
    projection.setToIdentity();
    projection.perspective(fovY, aspect, nearPlane, farPlane);
}

void Camera::SetLookAt(const QVector3D& eyeValue, const QVector3D& targetValue, const QVector3D& upValue)
{
    eye = eyeValue;
    target = targetValue;
    up = upValue;
    RebuildView();
}

void Camera::ResizeViewport(int width, int height)
{
    aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    projection.setToIdentity();
    projection.perspective(fovY, aspect, nearPlane, farPlane);
}

void Camera::RebuildView()
{
    view.setToIdentity();
    view.lookAt(eye, target, up);
}
