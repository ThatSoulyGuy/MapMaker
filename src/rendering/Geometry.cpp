#include "rendering/Geometry.hpp"
#include <cmath>
#include <utility>

static constexpr float PI_F = 3.14159265358979323846f;

GeometryData MakeCone(float radius, float height, int radialSegments)
{
    GeometryData data{};

    if (radialSegments < 3)
        radialSegments = 3;

    const float halfHeight = height * 0.5f;
    const float slopeLength = std::sqrt((height * height) + (radius * radius));
    const float nxScale = height / slopeLength;
    const float ny = radius / slopeLength;

    const std::uint32_t apexIndex = 0;
    data.vertices.push_back(Vertex{QVector3D(0.0f, +halfHeight, 0.0f), QVector3D(0.0f, ny, 0.0f)});

    for (int i = 0; i < radialSegments; ++i)
    {
        const float theta = (static_cast<float>(i) / static_cast<float>(radialSegments)) * 2.0f * PI_F;

        auto [cosTheta, sinTheta] = std::pair{std::cos(theta), std::sin(theta)};

        const QVector3D position = QVector3D(radius * static_cast<float>(cosTheta), -halfHeight, radius * static_cast<float>(sinTheta));
        const QVector3D normal = QVector3D(static_cast<float>(cosTheta) * nxScale, ny, static_cast<float>(sinTheta) * nxScale).normalized();

        data.vertices.push_back(Vertex{position, normal});
    }

    for (int i = 0; i < radialSegments; ++i)
    {
        const std::uint32_t i0 = apexIndex;
        const std::uint32_t i1 = 1 + static_cast<std::uint32_t>(i);
        const std::uint32_t i2 = 1 + static_cast<std::uint32_t>((i + 1) % radialSegments);

        data.indices.push_back(i0);
        data.indices.push_back(i1);
        data.indices.push_back(i2);
    }

    const std::uint32_t baseCenterIndex = static_cast<std::uint32_t>(data.vertices.size());
    data.vertices.push_back(Vertex{QVector3D(0.0f, -halfHeight, 0.0f), QVector3D(0.0f, -1.0f, 0.0f)});

    const std::uint32_t baseRingStart = static_cast<std::uint32_t>(data.vertices.size());

    for (int i = 0; i < radialSegments; ++i)
    {
        const float theta = (static_cast<float>(i) / static_cast<float>(radialSegments)) * 2.0f * PI_F;

        auto [cosTheta, sinTheta] = std::pair{std::cos(theta), std::sin(theta)};

        const QVector3D position = QVector3D(radius * static_cast<float>(cosTheta), -halfHeight, radius * static_cast<float>(sinTheta));

        data.vertices.push_back(Vertex{position, QVector3D(0.0f, -1.0f, 0.0f)});
    }

    for (int i = 0; i < radialSegments; ++i)
    {
        const std::uint32_t i0 = baseCenterIndex;
        const std::uint32_t i1 = baseRingStart + static_cast<std::uint32_t>((i + 1) % radialSegments);
        const std::uint32_t i2 = baseRingStart + static_cast<std::uint32_t>(i);

        data.indices.push_back(i0);
        data.indices.push_back(i1);
        data.indices.push_back(i2);
    }

    return data;
}
