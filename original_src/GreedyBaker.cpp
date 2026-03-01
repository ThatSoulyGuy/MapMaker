#include <algorithm>
#include <cmath>
#include "GreedyBaker.hpp"
#include "GridConstants.hpp"

QVector<GeometryData> GreedyBaker::BakePerOwner(const QVector<Cube>& cubes)
{
    QVector<GeometryData> outs;
    outs.resize(cubes.size());

    if (cubes.isEmpty())
        return outs;

    // Build the voxel occupancy grid including both cubes AND slopes
    const Extents e = ComputeExtents(cubes);

    QVector<int> owner(static_cast<qsizetype>(e.nx * e.ny * e.nz), 0);

    for (int ci = 0; ci < cubes.size(); ++ci)
    {
        const Cube& c = cubes[ci];

        const int x0 = c.origin.x - e.min.x;
        const int y0 = c.origin.y - e.min.y;
        const int z0 = c.origin.z - e.min.z;
        const int x1 = x0 + c.size.x;
        const int y1 = y0 + c.size.y;
        const int z1 = z0 + c.size.z;

        // Mark all voxels occupied by this cube/slope
        for (int z = z0; z < z1; ++z)
        {
            for (int y = y0; y < y1; ++y)
            {
                for (int x = x0; x < x1; ++x)
                    owner[Index3(x, y, z, e.nx, e.ny, e.nz)] = ci + 1;
            }
        }
    }

    // Generate geometry for cubes using greedy meshing
    EmitGreedyAxisXSplit(owner, e, outs, cubes);
    EmitGreedyAxisYSplit(owner, e, outs, cubes);
    EmitGreedyAxisZSplit(owner, e, outs, cubes);

    // Generate geometry for slopes with occlusion checking
    for (int ci = 0; ci < cubes.size(); ++ci)
    {
        const Cube& c = cubes[ci];

        if (c.shape == ShapeType::SLOPE)
        {
            GenerateSlopeGeometry(c, outs[ci], owner, e, ci);
        }
    }

    return outs;
}

void GreedyBaker::EmitGreedyAxisXSplit(const QVector<int>& owner, const Extents& e, QVector<GeometryData>& outs, const QVector<Cube>& cubes)
{
    const int ny = e.ny, nz = e.nz, nx = e.nx;

    QVector<int> mask(static_cast<qsizetype>(ny * nz), 0);

    for (int x = 0; x <= nx; ++x)
    {
        for (int z = 0; z < nz; ++z)
        {
            for (int y = 0; y < ny; ++y)
            {
                const int aOwn = (x > 0 ) ? owner[Index3(x-1, y, z, nx, ny, nz)] : 0;
                const int bOwn = (x < nx) ? owner[Index3(x,   y, z, nx, ny, nz)] : 0;

                int s = 0;

                if ((aOwn != 0) != (bOwn != 0))
                {
                    const int own = (aOwn != 0) ? aOwn : bOwn;
                    s = (aOwn != 0) ? +own : -own;
                }

                mask[y + ny * z] = s;
            }
        }

        int y = 0;

        while (y < ny)
        {
            int z = 0;

            while (z < nz)
            {
                const int s = mask[y + ny * z];

                if (s != 0)
                {
                    int w = 1;
                    while (z + w < nz && mask[y + ny * (z + w)] == s)
                        ++w;

                    int h = 1;
                    bool done = false;

                    while (y + h < ny && !done)
                    {
                        for (int k = 0; k < w; ++k)
                        {
                            if (mask[y + h + ny * (z + k)] != s)
                            {
                                done = true;
                                break;
                            }
                        }

                        if (!done)
                            ++h;
                    }

                    const bool posN = (s > 0);
                    const int ownerIdx = std::abs(s) - 1;

                    // Skip slopes - they generate their own geometry
                    if (cubes[ownerIdx].shape != ShapeType::SLOPE)
                        AddQuadX(x, y, y + h, z, z + w, posN, e, outs[ownerIdx], ownerIdx, cubes);

                    for (int yy = 0; yy < h; ++yy)
                    {
                        for (int kk = 0; kk < w; ++kk)
                            mask[y + yy + ny * (z + kk)] = 0;
                    }

                    z += w;
                }
                else
                    ++z;
            }

            ++y;
        }
    }
}

void GreedyBaker::EmitGreedyAxisYSplit(const QVector<int>& owner, const Extents& e, QVector<GeometryData>& outs, const QVector<Cube>& cubes)
{
    const int nx = e.nx, nz = e.nz, ny = e.ny;

    QVector<int> mask(static_cast<qsizetype>(nx * nz), 0);

    for (int y = 0; y <= ny; ++y)
    {
        for (int z = 0; z < nz; ++z)
        {
            for (int x = 0; x < nx; ++x)
            {
                const int aOwn = (y > 0) ? owner[Index3(x, y - 1, z, nx, ny, nz)] : 0;
                const int bOwn = (y < ny) ? owner[Index3(x, y, z, nx, ny, nz)] : 0;

                int s = 0;

                if ((aOwn != 0) != (bOwn != 0))
                {
                    const int own = (aOwn != 0) ? aOwn : bOwn;
                    s = (aOwn != 0) ? +own : -own;
                }

                mask[x + nx * z] = s;
            }
        }

        int x = 0;

        while (x < nx)
        {
            int z = 0;

            while (z < nz)
            {
                const int s = mask[x + nx * z];

                if (s != 0)
                {
                    int w = 1;
                    while (z + w < nz && mask[x + nx * (z + w)] == s)
                        ++w;

                    int h = 1;
                    bool done = false;

                    while (x + h < nx && !done)
                    {
                        for (int k = 0; k < w; ++k)
                        {
                            if (mask[x + h + nx * (z + k)] != s)
                            {
                                done = true;
                                break;
                            }
                        }

                        if (!done)
                            ++h;
                    }

                    const bool posN = (s > 0);
                    const int ownerIdx = std::abs(s) - 1;

                    // Skip slopes - they generate their own geometry
                    if (cubes[ownerIdx].shape != ShapeType::SLOPE)
                        AddQuadY(y, x, x + h, z, z + w, posN, e, outs[ownerIdx], ownerIdx, cubes);

                    for (int xx = 0; xx < h; ++xx)
                    {
                        for (int kk = 0; kk < w; ++kk)
                            mask[x + xx + nx * (z + kk)] = 0;
                    }

                    z += w;
                }
                else
                    ++z;
            }

            ++x;
        }
    }
}

void GreedyBaker::EmitGreedyAxisZSplit(const QVector<int>& owner, const Extents& e, QVector<GeometryData>& outs, const QVector<Cube>& cubes)
{
    const int nx = e.nx, ny = e.ny, nz = e.nz;
    QVector<int> mask(static_cast<qsizetype>(nx * ny), 0);

    for (int z = 0; z <= nz; ++z)
    {
        for (int y = 0; y < ny; ++y)
        {
            for (int x = 0; x < nx; ++x)
            {
                const int aOwn = (z > 0) ? owner[Index3(x, y, z - 1, nx, ny, nz)] : 0;
                const int bOwn = (z < nz) ? owner[Index3(x, y, z,     nx, ny, nz)] : 0;

                int s = 0;

                if ((aOwn != 0) != (bOwn != 0))
                {
                    const int own = (aOwn != 0) ? aOwn : bOwn;

                    s = (aOwn != 0) ? +own : -own;
                }

                mask[x + nx * y] = s;
            }
        }

        int y = 0;

        while (y < ny)
        {
            int x = 0;

            while (x < nx)
            {
                const int s = mask[x + nx * y];

                if (s != 0)
                {
                    int w = 1;
                    while (x + w < nx && mask[x + w + nx * y] == s) ++w;

                    int h = 1;
                    bool done = false;
                    while (y + h < ny && !done)
                    {
                        for (int k = 0; k < w; ++k)
                        {
                            if (mask[x + k + nx * (y + h)] != s)
                            {
                                done = true;
                                break;
                            }
                        }

                        if (!done)
                            ++h;
                    }

                    const bool posN = (s > 0);
                    const int ownerIdx = std::abs(s) - 1;

                    // Skip slopes - they generate their own geometry
                    if (cubes[ownerIdx].shape != ShapeType::SLOPE)
                        AddQuadZ(z, x, x + w, y, y + h, posN, e, outs[ownerIdx], ownerIdx, cubes);

                    for (int yy = 0; yy < h; ++yy)
                    {
                        for (int kk = 0; kk < w; ++kk)
                            mask[x + kk + nx * (y + yy)] = 0;
                    }

                    x += w;
                }
                else
                    ++x;
            }

            ++y;
        }
    }
}

GreedyBaker::Extents GreedyBaker::ComputeExtents(const QVector<Cube>& cubes) const
{
    Extents e;

    if (cubes.isEmpty())
    {
        e.min = {0,0,0};
        e.max = {1,1,1};
        e.nx = e.ny = e.nz = 1;

        return e;
    }

    e.min = cubes.front().origin;

    Grid3i maxCorner{cubes.front().origin.x + cubes.front().size.x, cubes.front().origin.y + cubes.front().size.y, cubes.front().origin.z + cubes.front().size.z};

    for (const Cube& c : cubes)
    {
        e.min.x = std::min(e.min.x, c.origin.x);
        e.min.y = std::min(e.min.y, c.origin.y);
        e.min.z = std::min(e.min.z, c.origin.z);

        maxCorner.x = std::max(maxCorner.x, c.origin.x + c.size.x);
        maxCorner.y = std::max(maxCorner.y, c.origin.y + c.size.y);
        maxCorner.z = std::max(maxCorner.z, c.origin.z + c.size.z);
    }

    e.max = maxCorner;
    e.nx = std::max(1, e.max.x - e.min.x);
    e.ny = std::max(1, e.max.y - e.min.y);
    e.nz = std::max(1, e.max.z - e.min.z);

    return e;
}

GeometryData GreedyBaker::Bake(const QVector<Cube>& cubes)
{
    GeometryData out{};

    if (cubes.isEmpty())
        return out;

    const Extents e = ComputeExtents(cubes);

    QVector<int> owner(static_cast<qsizetype>(e.nx * e.ny * e.nz), 0);

    for (int ci = 0; ci < cubes.size(); ++ci)
    {
        const Cube& c = cubes[ci];

        const int x0 = c.origin.x - e.min.x;
        const int y0 = c.origin.y - e.min.y;
        const int z0 = c.origin.z - e.min.z;
        const int x1 = x0 + c.size.x;
        const int y1 = y0 + c.size.y;
        const int z1 = z0 + c.size.z;

        for (int z = z0; z < z1; ++z)
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                    owner[Index3(x, y, z, e.nx, e.ny, e.nz)] = ci + 1;
    }

    EmitGreedyAxisX(owner, e, out, cubes);
    EmitGreedyAxisY(owner, e, out, cubes);
    EmitGreedyAxisZ(owner, e, out, cubes);

    // Generate geometry for slopes with occlusion checking
    for (int ci = 0; ci < cubes.size(); ++ci)
    {
        const Cube& c = cubes[ci];

        if (c.shape == ShapeType::SLOPE)
        {
            GenerateSlopeGeometry(c, out, owner, e, ci);
        }
    }

    return out;
}

void GreedyBaker::EmitGreedyAxisX(const QVector<int>& owner, const Extents& e, GeometryData& out, const QVector<Cube>& cubes)
{
    const int ny = e.ny, nz = e.nz, nx = e.nx;

    QVector<int> mask(static_cast<qsizetype>(ny * nz), 0);

    for (int x = 0; x <= nx; ++x)
    {
        for (int z = 0; z < nz; ++z)
        {
            for (int y = 0; y < ny; ++y)
            {
                const int aOwn = (x > 0 ) ? owner[Index3(x-1, y, z, nx, ny, nz)] : 0;
                const int bOwn = (x < nx) ? owner[Index3(x,   y, z, nx, ny, nz)] : 0;

                int s = 0;

                if ((aOwn != 0) != (bOwn != 0))
                {
                    const int own = (aOwn != 0) ? aOwn : bOwn;

                    s = (aOwn != 0) ? +own : -own;
                }

                mask[y + ny * z] = s;
            }
        }

        int y = 0;

        while (y < ny)
        {
            int z = 0;

            while (z < nz)
            {
                const int s = mask[y + ny * z];

                if (s != 0)
                {
                    int w = 1;

                    while (z + w < nz && mask[y + ny * (z + w)] == s)
                        ++w;

                    int h = 1;
                    bool done = false;

                    while (y + h < ny && !done)
                    {
                        for (int k = 0; k < w; ++k)
                        {
                            if (mask[y + h + ny * (z + k)] != s)
                            {
                                done = true;
                                break;
                            }
                        }

                        if (!done)
                            ++h;
                    }

                    const bool posN = (s > 0);
                    const int ownerIdx = std::abs(s) - 1;

                    // Skip slopes - they generate their own geometry
                    if (cubes[ownerIdx].shape != ShapeType::SLOPE)
                        AddQuadX(x, y, y + h, z, z + w, posN, e, out, ownerIdx, cubes);

                    for (int yy = 0; yy < h; ++yy)
                    {
                        for (int kk = 0; kk < w; ++kk)
                            mask[y + yy + ny * (z + kk)] = 0;
                    }

                    z += w;
                }
                else ++z;
            }
            ++y;
        }
    }
}

void GreedyBaker::EmitGreedyAxisY(const QVector<int>& owner, const Extents& e, GeometryData& out, const QVector<Cube>& cubes)
{
    const int nx = e.nx, nz = e.nz, ny = e.ny;

    QVector<int> mask(static_cast<qsizetype>(nx * nz), 0);

    for (int y = 0; y <= ny; ++y)
    {
        for (int z = 0; z < nz; ++z)
        {
            for (int x = 0; x < nx; ++x)
            {
                const int aOwn = (y > 0) ? owner[Index3(x, y - 1, z, nx, ny, nz)] : 0;
                const int bOwn = (y < ny) ? owner[Index3(x, y, z, nx, ny, nz)] : 0;

                int s = 0;

                if ((aOwn != 0) != (bOwn != 0))
                {
                    const int own = (aOwn != 0) ? aOwn : bOwn;

                    s = (aOwn != 0) ? +own : -own;
                }

                mask[x + nx * z] = s;
            }
        }

        int x = 0;

        while (x < nx)
        {
            int z = 0;

            while (z < nz)
            {
                const int s = mask[x + nx * z];

                if (s != 0)
                {
                    int w = 1;

                    while (z + w < nz && mask[x + nx * (z + w)] == s)
                        ++w;

                    int h = 1;
                    bool done = false;

                    while (x + h < nx && !done)
                    {
                        for (int k = 0; k < w; ++k)
                        {
                            if (mask[x + h + nx * (z + k)] != s)
                            {
                                done = true;
                                break;
                            }
                        }

                        if (!done)
                            ++h;
                    }

                    const bool posN = (s > 0);
                    const int ownerIdx = std::abs(s) - 1;

                    // Skip slopes - they generate their own geometry
                    if (cubes[ownerIdx].shape != ShapeType::SLOPE)
                        AddQuadY(y, x, x + h, z, z + w, posN, e, out, ownerIdx, cubes);

                    for (int xx = 0; xx < h; ++xx)
                    {
                        for (int kk = 0; kk < w; ++kk)
                            mask[x + xx + nx * (z + kk)] = 0;
                    }

                    z += w;
                }
                else
                    ++z;
            }

            ++x;
        }
    }
}

void GreedyBaker::EmitGreedyAxisZ(const QVector<int>& owner, const Extents& e, GeometryData& out, const QVector<Cube>& cubes)
{
    const int nx = e.nx, ny = e.ny, nz = e.nz;
    QVector<int> mask(static_cast<qsizetype>(nx * ny), 0);

    for (int z = 0; z <= nz; ++z)
    {
        for (int y = 0; y < ny; ++y)
        {
            for (int x = 0; x < nx; ++x)
            {
                const int aOwn = (z > 0) ? owner[Index3(x, y, z - 1, nx, ny, nz)] : 0;
                const int bOwn = (z < nz) ? owner[Index3(x, y, z,     nx, ny, nz)] : 0;

                int s = 0;

                if ((aOwn != 0) != (bOwn != 0))
                {
                    const int own = (aOwn != 0) ? aOwn : bOwn;

                    s = (aOwn != 0) ? +own : -own;
                }

                mask[x + nx * y] = s;
            }
        }

        int y = 0;

        while (y < ny)
        {
            int x = 0;

            while (x < nx)
            {
                const int s = mask[x + nx * y];

                if (s != 0)
                {
                    int w = 1;

                    while (x + w < nx && mask[x + w + nx * y] == s)
                        ++w;

                    int h = 1;
                    bool done = false;

                    while (y + h < ny && !done)
                    {
                        for (int k = 0; k < w; ++k)
                        {
                            if (mask[x + k + nx * (y + h)] != s)
                            {
                                done = true;
                                break;
                            }
                        }

                        if (!done)
                            ++h;
                    }

                    const bool posN = (s > 0);
                    const int ownerIdx = std::abs(s) - 1;

                    // Skip slopes - they generate their own geometry
                    if (cubes[ownerIdx].shape != ShapeType::SLOPE)
                        AddQuadZ(z, x, x + w, y, y + h, posN, e, out, ownerIdx, cubes);

                    for (int yy = 0; yy < h; ++yy)
                    {
                        for (int kk = 0; kk < w; ++kk)
                            mask[x + kk + nx * (y + yy)] = 0;
                    }

                    x += w;
                }
                else
                    ++x;
            }

            ++y;
        }
    }
}

void GreedyBaker::AddQuadX(int xPlane, int y0, int y1, int z0, int z1, bool posNormal, const Extents& e, GeometryData& out, int ownerIdx, const QVector<Cube>& cubes)
{
    const float sWorld = 1.0f / GRID_SIZE;

    QVector<Vertex> v(4);

    const float xw = (e.min.x + xPlane) * GRID_SIZE;
    const float y0w = (e.min.y + y0) * GRID_SIZE;
    const float y1w = (e.min.y + y1) * GRID_SIZE;
    const float z0w = (e.min.z + z0) * GRID_SIZE;
    const float z1w = (e.min.z + z1) * GRID_SIZE;

    const QVector3D n = posNormal ? QVector3D(+1,0,0) : QVector3D(-1,0,0);

    if (posNormal)
    {
        v[0].position = {xw, y0w, z0w};
        v[1].position = {xw, y1w, z0w};
        v[2].position = {xw, y1w, z1w};
        v[3].position = {xw, y0w, z1w};
    }
    else
    {
        v[0].position = {xw, y0w, z1w};
        v[1].position = {xw, y1w, z1w};
        v[2].position = {xw, y1w, z0w};
        v[3].position = {xw, y0w, z0w};
    }

    const UvTransform& T = cubes[ownerIdx].uvX;

    for (auto& vv : v)
    {
        vv.normal = n;

        float u = vv.position.z() * sWorld;
        float wv = vv.position.y() * sWorld;

        if (posNormal)
            u = -u;

        QVector2D uv(u, wv);

        uv = uv * T.scale + T.offset;
        vv.texcoord = uv;
    }
    const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());

    out.vertices.push_back(v[0]);
    out.vertices.push_back(v[1]);
    out.vertices.push_back(v[2]);
    out.vertices.push_back(v[3]);
    out.indices.push_back(base + 0);
    out.indices.push_back(base + 1);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 0);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 3);
}

void GreedyBaker::AddQuadY(int yPlane, int x0, int x1, int z0, int z1, bool posNormal, const Extents& e, GeometryData& out, int ownerIdx, const QVector<Cube>& cubes)
{
    const float sWorld = 1.0f / GRID_SIZE;

    const float yw = (e.min.y + yPlane) * GRID_SIZE;
    const float x0w = (e.min.x + x0) * GRID_SIZE;
    const float x1w = (e.min.x + x1) * GRID_SIZE;
    const float z0w = (e.min.z + z0) * GRID_SIZE;
    const float z1w = (e.min.z + z1) * GRID_SIZE;

    const QVector3D n = posNormal ? QVector3D(0.0f, +1.0f, 0.0f) : QVector3D(0.0f, -1.0f, 0.0f);

    QVector<Vertex> v(4);

    if (posNormal)
    {
        v[0].position = {x0w, yw, z1w};
        v[1].position = {x1w, yw, z1w};
        v[2].position = {x1w, yw, z0w};
        v[3].position = {x0w, yw, z0w};
    }
    else
    {
        v[0].position = {x0w, yw, z0w};
        v[1].position = {x1w, yw, z0w};
        v[2].position = {x1w, yw, z1w};
        v[3].position = {x0w, yw, z1w};
    }

    const UvTransform& T = cubes[ownerIdx].uvY;

    for (auto& vv : v)
    {
        vv.normal = n;

        float u = vv.position.x() * sWorld;
        float wv = vv.position.z() * sWorld;

        if (posNormal)
            wv = -wv;

        QVector2D uv(u, wv);

        uv = uv * T.scale + T.offset;
        vv.texcoord = uv;
    }

    const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());

    out.vertices.push_back(v[0]);
    out.vertices.push_back(v[1]);
    out.vertices.push_back(v[2]);
    out.vertices.push_back(v[3]);

    out.indices.push_back(base + 0);
    out.indices.push_back(base + 1);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 0);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 3);
}

void GreedyBaker::AddQuadZ(int zPlane, int x0, int x1, int y0, int y1, bool posNormal, const Extents& e, GeometryData& out, int ownerIdx, const QVector<Cube>& cubes)
{
    const float sWorld = 1.0f / GRID_SIZE;

    const float zw = (e.min.z + zPlane) * GRID_SIZE;
    const float x0w = (e.min.x + x0) * GRID_SIZE;
    const float x1w = (e.min.x + x1) * GRID_SIZE;
    const float y0w = (e.min.y + y0) * GRID_SIZE;
    const float y1w = (e.min.y + y1) * GRID_SIZE;

    const QVector3D n = posNormal ? QVector3D(0.0f, 0.0f, +1.0f) : QVector3D(0.0f, 0.0f, -1.0f);

    QVector<Vertex> v(4);

    if (posNormal)
    {
        v[0].position = {x0w, y0w, zw};
        v[1].position = {x1w, y0w, zw};
        v[2].position = {x1w, y1w, zw};
        v[3].position = {x0w, y1w, zw};
    }
    else
    {
        v[0].position = {x1w, y0w, zw};
        v[1].position = {x0w, y0w, zw};
        v[2].position = {x0w, y1w, zw};
        v[3].position = {x1w, y1w, zw};
    }

    const UvTransform& T = cubes[ownerIdx].uvZ;

    for (auto& vv : v)
    {
        vv.normal = n;

        float u = vv.position.x() * sWorld;
        float wv = vv.position.y() * sWorld;

        if (!posNormal)
            u = -u;

        QVector2D uv(u, wv);

        uv = uv * T.scale + T.offset;
        vv.texcoord = uv;
    }

    const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());

    out.vertices.push_back(v[0]);
    out.vertices.push_back(v[1]);
    out.vertices.push_back(v[2]);
    out.vertices.push_back(v[3]);

    out.indices.push_back(base + 0);
    out.indices.push_back(base + 1);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 0);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 3);
}


void GreedyBaker::GenerateSlopeGeometry(const Cube& cube, GeometryData& out, const QVector<int>& owner, const Extents& e, int cubeIndex)
{
    const float sWorld = 1.0f / GRID_SIZE;
    const QVector3D minW(cube.origin.x * GRID_SIZE, cube.origin.y * GRID_SIZE, cube.origin.z * GRID_SIZE);
    const QVector3D sizeW(cube.size.x * GRID_SIZE, cube.size.y * GRID_SIZE, cube.size.z * GRID_SIZE);

    const float startH = cube.slopeHeightStart * GRID_SIZE;
    const float endH = cube.slopeHeightEnd * GRID_SIZE;

    // Helper to check if a face is occluded by checking if there's a different object
    // occupying the voxels on the other side of this face
    auto isOccluded = [&](int x0, int y0, int z0, int x1, int y1, int z1, int dx, int dy, int dz) -> bool {
        // Check all voxels in the face region
        for (int z = z0; z < z1; ++z) {
            for (int y = y0; y < y1; ++y) {
                for (int x = x0; x < x1; ++x) {
                    // Check the adjacent voxel in the direction of the normal
                    const int ax = x + dx;
                    const int ay = y + dy;
                    const int az = z + dz;

                    // If out of bounds, not occluded
                    if (ax < 0 || ax >= e.nx || ay < 0 || ay >= e.ny || az < 0 || az >= e.nz)
                        return false;

                    // Check if occupied by a different object
                    const int adjOwner = owner[Index3(ax, ay, az, e.nx, e.ny, e.nz)];
                    if (adjOwner == 0 || adjOwner == cubeIndex + 1)
                        return false; // Not occupied or occupied by self
                }
            }
        }
        // All voxels in the face are adjacent to a different object
        return true;
    };

    auto emitQuad = [&](const QVector3D p[4], const QVector3D& normal, char uvAxis, bool flip, const UvTransform& uvt) {
        std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());
        for (int i = 0; i < 4; ++i) {
            Vertex v; v.position = p[i]; v.normal = normal;
            float u = 0, w = 0;
            if (uvAxis == 'x') { u = p[i].z() * sWorld; w = p[i].y() * sWorld; if (flip) u = -u; }
            else if (uvAxis == 'y') { u = p[i].x() * sWorld; w = p[i].z() * sWorld; if (flip) w = -w; }
            else { u = p[i].x() * sWorld; w = p[i].y() * sWorld; if (flip) u = -u; }
            v.texcoord = QVector2D(u, w) * uvt.scale + uvt.offset;
            out.vertices.push_back(v);
        }
        out.indices.push_back(base); out.indices.push_back(base+1); out.indices.push_back(base+2);
        out.indices.push_back(base); out.indices.push_back(base+2); out.indices.push_back(base+3);
    };
    auto emitTri = [&](const QVector3D p[3], const QVector3D& normal, char uvAxis, bool flip, const UvTransform& uvt) {
        std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());
        for (int i = 0; i < 3; ++i) {
            Vertex v; v.position = p[i]; v.normal = normal;
            float u = 0, w = 0;
            if (uvAxis == 'x') { u = p[i].z() * sWorld; w = p[i].y() * sWorld; if (flip) u = -u; }
            else if (uvAxis == 'y') { u = p[i].x() * sWorld; w = p[i].z() * sWorld; if (flip) w = -w; }
            else { u = p[i].x() * sWorld; w = p[i].y() * sWorld; if (flip) u = -u; }
            v.texcoord = QVector2D(u, w) * uvt.scale + uvt.offset;
            out.vertices.push_back(v);
        }
        out.indices.push_back(base); out.indices.push_back(base+1); out.indices.push_back(base+2);
    };

    if (cube.slopeDir == SlopeDirection::POSITIVE_Y) {
        // Rises from -Z (start) to +Z (end)
        QVector3D v0(minW.x(), minW.y(), minW.z());
        QVector3D v1(minW.x() + sizeW.x(), minW.y(), minW.z());
        QVector3D v2(minW.x() + sizeW.x(), minW.y(), minW.z() + sizeW.z());
        QVector3D v3(minW.x(), minW.y(), minW.z() + sizeW.z());
        QVector3D v4(minW.x(), minW.y() + startH, minW.z());
        QVector3D v5(minW.x() + sizeW.x(), minW.y() + startH, minW.z());
        QVector3D v6(minW.x() + sizeW.x(), minW.y() + endH, minW.z() + sizeW.z());
        QVector3D v7(minW.x(), minW.y() + endH, minW.z() + sizeW.z());

        // Compute voxel coordinates relative to extents
        const int x0 = cube.origin.x - e.min.x;
        const int y0 = cube.origin.y - e.min.y;
        const int z0 = cube.origin.z - e.min.z;
        const int x1 = x0 + cube.size.x;
        const int y1 = y0 + cube.size.y;
        const int z1 = z0 + cube.size.z;

        // Bottom face - fully planar, can check entire face for occlusion
        if (!isOccluded(x0, y0, z0, x1, y0 + 1, z1, 0, -1, 0)) {
            QVector3D q1[] = {v0,v1,v2,v3}; emitQuad(q1, QVector3D(0,-1,0), 'y', false, cube.uvY);
        }

        // Left side faces - triangular, always emit (partial occlusion is complex)
        // TODO: Implement proper partial occlusion by subdividing triangular faces
        QVector3D t1[] = {v0,v3,v7}; emitTri(t1, QVector3D(-1,0,0), 'x', false, cube.uvX);
        QVector3D t2[] = {v0,v7,v4}; emitTri(t2, QVector3D(-1,0,0), 'x', false, cube.uvX);

        // Right side faces - triangular, always emit (partial occlusion is complex)
        // TODO: Implement proper partial occlusion by subdividing triangular faces
        QVector3D t3[] = {v1,v5,v6}; emitTri(t3, QVector3D(1,0,0), 'x', true, cube.uvX);
        QVector3D t4[] = {v1,v6,v2}; emitTri(t4, QVector3D(1,0,0), 'x', true, cube.uvX);

        // Start face - rectangular but height limited by startH
        // The face goes from y0 to y0+startH, not the full y1
        const int startHeightVoxels = std::max(1, static_cast<int>(std::ceil(cube.slopeHeightStart)));
        if (!isOccluded(x0, y0, z0, x1, y0 + startHeightVoxels, z0 + 1, 0, 0, -1)) {
            QVector3D q2[] = {v0,v1,v5,v4}; emitQuad(q2, QVector3D(0,0,-1), 'z', true, cube.uvZ);
        }

        // End face - rectangular but height limited by endH
        const int endHeightVoxels = std::max(1, static_cast<int>(std::ceil(cube.slopeHeightEnd)));
        if (!isOccluded(x0, y0, z1 - 1, x1, y0 + endHeightVoxels, z1, 0, 0, 1)) {
            QVector3D q3[] = {v3,v2,v6,v7}; emitQuad(q3, QVector3D(0,0,1), 'z', false, cube.uvZ);
        }

        // Sloped top face - always emit (it's the defining feature)
        QVector3D slopeNormal = QVector3D::crossProduct(v5-v4, v7-v4).normalized();
        QVector3D q4[] = {v4,v5,v6,v7}; emitQuad(q4, slopeNormal, 'y', true, cube.uvY);
    } else {
        // Default: render as cube (for other slope directions not yet implemented)
        QVector3D v0(minW.x(), minW.y(), minW.z());
        QVector3D v1(minW.x() + sizeW.x(), minW.y(), minW.z());
        QVector3D v2(minW.x() + sizeW.x(), minW.y(), minW.z() + sizeW.z());
        QVector3D v3(minW.x(), minW.y(), minW.z() + sizeW.z());
        QVector3D v4(minW.x(), minW.y() + sizeW.y(), minW.z());
        QVector3D v5(minW.x() + sizeW.x(), minW.y() + sizeW.y(), minW.z());
        QVector3D v6(minW.x() + sizeW.x(), minW.y() + sizeW.y(), minW.z() + sizeW.z());
        QVector3D v7(minW.x(), minW.y() + sizeW.y(), minW.z() + sizeW.z());

        // Compute voxel coordinates relative to extents
        const int x0 = cube.origin.x - e.min.x;
        const int y0 = cube.origin.y - e.min.y;
        const int z0 = cube.origin.z - e.min.z;
        const int x1 = x0 + cube.size.x;
        const int y1 = y0 + cube.size.y;
        const int z1 = z0 + cube.size.z;

        if (!isOccluded(x0, y0, z0, x1, y0 + 1, z1, 0, -1, 0)) {
            QVector3D q1[] = {v0,v1,v2,v3}; emitQuad(q1, QVector3D(0,-1,0), 'y', false, cube.uvY);
        }
        if (!isOccluded(x0, y1 - 1, z0, x1, y1, z1, 0, 1, 0)) {
            QVector3D q2[] = {v4,v7,v6,v5}; emitQuad(q2, QVector3D(0,1,0), 'y', false, cube.uvY);
        }
        if (!isOccluded(x0, y0, z0, x1, y1, z0 + 1, 0, 0, -1)) {
            QVector3D q3[] = {v0,v4,v5,v1}; emitQuad(q3, QVector3D(0,0,-1), 'z', true, cube.uvZ);
        }
        if (!isOccluded(x0, y0, z0, x0 + 1, y1, z1, -1, 0, 0)) {
            QVector3D q4[] = {v3,v7,v4,v0}; emitQuad(q4, QVector3D(-1,0,0), 'x', false, cube.uvX);
        }
        if (!isOccluded(x1 - 1, y0, z0, x1, y1, z1, 1, 0, 0)) {
            QVector3D q5[] = {v1,v5,v6,v2}; emitQuad(q5, QVector3D(1,0,0), 'x', true, cube.uvX);
        }
        if (!isOccluded(x0, y0, z1 - 1, x1, y1, z1, 0, 0, 1)) {
            QVector3D q6[] = {v2,v6,v7,v3}; emitQuad(q6, QVector3D(0,0,1), 'z', false, cube.uvZ);
        }
    }
}
