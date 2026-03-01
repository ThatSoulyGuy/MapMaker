#ifndef TRANSFORM_HPP
#define TRANSFORM_HPP

#include <QVector3D>
#include <QQuaternion>
#include <QMatrix4x4>

class Transform
{

public:

    Transform() = default;

    void SetPosition(const QVector3D& value)
    {
        position = value;
        dirty = true;
    }

    void SetRotation(const QQuaternion& value)
    {
        rotation = value;
        dirty = true;
    }

    void SetScale(const QVector3D& value)
    {
        scale = value;
        dirty = true;
    }

    const QVector3D& GetPosition() const
    {
        return position;
    }

    const QQuaternion& GetRotation() const
    {
        return rotation;
    }

    const QVector3D& GetScale() const
    {
        return scale;
    }

    const QMatrix4x4& GetMatrix()
    {
        if (dirty)
            Recalculate();

        return matrix;
    }

private:

    void Recalculate()
    {
        matrix.setToIdentity();
        matrix.translate(position);
        matrix.rotate(rotation);
        matrix.scale(scale);

        dirty = false;
    }

    QVector3D position{0.0f, 0.0f, 0.0f};
    QQuaternion rotation{};
    QVector3D scale{1.0f, 1.0f, 1.0f};
    QMatrix4x4 matrix{};

    bool dirty{true};
};

#endif
