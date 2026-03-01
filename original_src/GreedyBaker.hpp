#ifndef GREEDYBAKER_HPP
#define GREEDYBAKER_HPP

#include "MapDocument.hpp"
#include "Geometry.hpp"

class GreedyBaker
{

public:

    GeometryData Bake(const QVector<Cube>& cubes);
    QVector<GeometryData> BakePerOwner(const QVector<Cube>& cubes);

private:

    struct Extents { Grid3i min; Grid3i max; int nx; int ny; int nz; };

    Extents ComputeExtents(const QVector<Cube>& cubes) const;

    void EmitGreedyAxisXSplit(const QVector<int>& owner, const Extents& e, QVector<GeometryData>& outs, const QVector<Cube>& cubes);
    void EmitGreedyAxisYSplit(const QVector<int>& owner, const Extents& e, QVector<GeometryData>& outs, const QVector<Cube>& cubes);
    void EmitGreedyAxisZSplit(const QVector<int>& owner, const Extents& e, QVector<GeometryData>& outs, const QVector<Cube>& cubes);

    void EmitGreedyAxisX(const QVector<int>& occ, const Extents& e, GeometryData& out, const QVector<Cube>& cubes);
    void EmitGreedyAxisY(const QVector<int>& occ, const Extents& e, GeometryData& out, const QVector<Cube>& cubes);
    void EmitGreedyAxisZ(const QVector<int>& occ, const Extents& e, GeometryData& out, const QVector<Cube>& cubes);

    void AddQuadX(int xPlane, int y0, int y1, int z0, int z1, bool posNormal, const Extents& e, GeometryData& out, int ownerIdx, const QVector<Cube>& cubes);
    void AddQuadY(int yPlane, int x0, int x1, int z0, int z1, bool posNormal, const Extents& e, GeometryData& out, int ownerIdx, const QVector<Cube>& cubes);
    void AddQuadZ(int zPlane, int x0, int x1, int y0, int y1, bool posNormal, const Extents& e, GeometryData& out, int ownerIdx, const QVector<Cube>& cubes);

    void GenerateSlopeGeometry(const Cube& cube, GeometryData& out, const QVector<int>& owner, const Extents& e, int cubeIndex);

    static inline int Index3(int x, int y, int z, int nx, int ny, int nz) { return x + nx * (y + ny * z); }
};

#endif
