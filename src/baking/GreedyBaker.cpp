#include <algorithm>
#include <cmath>
#include "baking/GreedyBaker.hpp"
#include "core/GridConstants.hpp"

static constexpr float CLIP_EPS = 0.001f;

// ===================================================================
// Registry → BakeCube list
// ===================================================================

QVector<BakeCube> GreedyBaker::BuildCubesFromRegistry(const ecs::Registry& registry)
{
    QVector<BakeCube> cubes;

    for (ecs::Entity e : registry.Alive())
    {
        if (registry.Has<ecs::ImportedMeshComponent>(e) ||
            registry.Has<ecs::GameObjectComponent>(e))
            continue;

        BakeCube c;
        c.id = registry.GetUuid(e);
        c.name = registry.Get<ecs::NameComponent>(e).name;

        const auto& gt = registry.Get<ecs::GridTransformComponent>(e);
        c.origin = gt.origin;
        c.size = gt.size;

        c.shape = registry.Get<ecs::ShapeComponent>(e).shape;
        c.materialId = registry.Get<ecs::MaterialRefComponent>(e).materialId;

        const auto& uv = registry.Get<ecs::UvComponent>(e);
        c.uvX = uv.uvX;
        c.uvY = uv.uvY;
        c.uvZ = uv.uvZ;

        if (registry.Has<ecs::SlopeComponent>(e))
        {
            const auto& slope = registry.Get<ecs::SlopeComponent>(e);
            c.slopeHeightAxis = slope.heightAxis;
            c.slopeSweepAxis = slope.sweepAxis;
            c.slopeHeightStart = slope.heightStart;
            c.slopeHeightEnd = slope.heightEnd;
        }

        cubes.push_back(c);
    }

    return cubes;
}

// ===================================================================
// Shape dispatch: volume description  (the ONLY shape-aware function)
// ===================================================================

GreedyBaker::EntityVolume GreedyBaker::BuildEntityVolume(const BakeCube& cube)
{
    const float G = GRID_SIZE;

    const float ox = cube.origin.x * G;
    const float oy = cube.origin.y * G;
    const float oz = cube.origin.z * G;
    const float sx = cube.size.x * G;
    const float sy = cube.size.y * G;
    const float sz = cube.size.z * G;

    EntityVolume vol;
    vol.aabbMin[0] = ox;       vol.aabbMin[1] = oy;       vol.aabbMin[2] = oz;
    vol.aabbMax[0] = ox + sx;  vol.aabbMax[1] = oy + sy;  vol.aabbMax[2] = oz + sz;

    if (cube.shape == ShapeType::SLOPE)
    {
        const float startH = cube.slopeHeightStart * G;
        const float endH   = cube.slopeHeightEnd * G;

        // Decode axis index (0=X, 1=Y, 2=Z) and sign (+1/-1) from each direction
        auto axisIndex = [](SlopeDirection d) -> int {
            switch (d) {
            case SlopeDirection::POSITIVE_X: case SlopeDirection::NEGATIVE_X: return 0;
            case SlopeDirection::POSITIVE_Y: case SlopeDirection::NEGATIVE_Y: return 1;
            case SlopeDirection::POSITIVE_Z: case SlopeDirection::NEGATIVE_Z: return 2;
            }
            return 1;
        };
        auto axisSign = [](SlopeDirection d) -> float {
            switch (d) {
            case SlopeDirection::POSITIVE_X: case SlopeDirection::POSITIVE_Y: case SlopeDirection::POSITIVE_Z: return 1.0f;
            case SlopeDirection::NEGATIVE_X: case SlopeDirection::NEGATIVE_Y: case SlopeDirection::NEGATIVE_Z: return -1.0f;
            }
            return 1.0f;
        };

        const int   hAxis = axisIndex(cube.slopeHeightAxis);
        const float hSign = axisSign(cube.slopeHeightAxis);
        const int   sAxis = axisIndex(cube.slopeSweepAxis);
        const float sSign = axisSign(cube.slopeSweepAxis);

        // Skip degenerate case where both axes are the same
        if (hAxis == sAxis) return vol;

        const float origin[3] = { ox, oy, oz };
        const float size[3]   = { sx, sy, sz };

        // Tighten AABB on the height axis (clamp to entity size to prevent expansion)
        const float maxH = std::min(std::max(startH, endH), size[hAxis]);
        if (hSign > 0.0f)
            vol.aabbMax[hAxis] = origin[hAxis] + maxH;
        else
            vol.aabbMin[hAxis] = origin[hAxis] + size[hAxis] - maxH;

        // Base of the slope along the height axis
        const float base = (hSign > 0.0f)
            ? origin[hAxis]
            : origin[hAxis] + size[hAxis];

        // Build the sloping half-plane.
        // The slope surface height varies from startH to endH along the sweep axis.
        //   alpha = (endH - startH) / size[sAxis]
        //
        // For hSign > 0 (positive height): inside is h < surface
        // For hSign < 0 (negative height): inside is h > surface, i.e. -h < -surface
        //
        // For sSign > 0: sweep goes from origin[sAxis] to origin[sAxis]+size[sAxis]
        // For sSign < 0: sweep goes from origin[sAxis]+size[sAxis] to origin[sAxis]

        if (size[sAxis] > CLIP_EPS)
        {
            // Clamp heights to entity size along height axis
            const float clampedStart = std::min(startH, size[hAxis]);
            const float clampedEnd   = std::min(endH,   size[hAxis]);
            const float alpha = (clampedEnd - clampedStart) / size[sAxis];

            float n[3] = {0.0f, 0.0f, 0.0f};
            float d = 0.0f;

            n[hAxis] = hSign;

            if (sSign > 0.0f)
            {
                // hSign*h - alpha*s < hSign*base + clampedStart - alpha*origin[sAxis]
                n[sAxis] = -alpha;
                d = hSign * base + clampedStart - alpha * origin[sAxis];
            }
            else
            {
                // hSign*h + alpha*s < hSign*base + clampedStart + alpha*(origin[sAxis] + size[sAxis])
                n[sAxis] = alpha;
                d = hSign * base + clampedStart + alpha * (origin[sAxis] + size[sAxis]);
            }

            HalfPlane hp{};
            hp.nx = n[0];
            hp.ny = n[1];
            hp.nz = n[2];
            hp.d  = d;
            vol.extraPlanes.push_back(hp);
        }
    }

    return vol;
}

// ===================================================================
// Brush plane: outward-facing normal (unit length) + distance
// Inside volume: dot(p, normal) < dist
// ===================================================================

struct BrushPlane
{
    QVector3D normal;
    float dist;
};

// ===================================================================
// Build explicit brush planes from EntityVolume
// ===================================================================

static QVector<BrushPlane> BuildBrushPlanes(const GreedyBaker::EntityVolume& vol)
{
    QVector<BrushPlane> planes;

    // 6 AABB planes (already unit normals)
    planes.push_back({{ 1, 0, 0}, vol.aabbMax[0]});
    planes.push_back({{-1, 0, 0}, -vol.aabbMin[0]});
    planes.push_back({{ 0, 1, 0}, vol.aabbMax[1]});
    planes.push_back({{ 0,-1, 0}, -vol.aabbMin[1]});
    planes.push_back({{ 0, 0, 1}, vol.aabbMax[2]});
    planes.push_back({{ 0, 0,-1}, -vol.aabbMin[2]});

    // Extra planes (normalize for correct winding generation)
    for (const auto& hp : vol.extraPlanes)
    {
        QVector3D n(hp.nx, hp.ny, hp.nz);
        float len = n.length();
        if (len < 0.0001f) continue;
        planes.push_back({n / len, hp.d / len});
    }

    return planes;
}

// ===================================================================
// Sutherland-Hodgman polygon clipping
// ===================================================================

// Clip polygon, keeping the inside part: dot(p, normal) < dist
static QVector<QVector3D> ClipPolygonKeepInside(
    const QVector<QVector3D>& poly,
    const QVector3D& normal, float dist)
{
    if (poly.size() < 3) return {};

    QVector<float> d(poly.size());
    for (int i = 0; i < poly.size(); ++i)
        d[i] = QVector3D::dotProduct(poly[i], normal) - dist;

    QVector<QVector3D> result;
    for (int i = 0; i < poly.size(); ++i)
    {
        int j = (i + 1) % poly.size();
        bool iIn = d[i] < CLIP_EPS;
        bool jIn = d[j] < CLIP_EPS;

        if (iIn) result.push_back(poly[i]);

        if (iIn != jIn)
        {
            float t = d[i] / (d[i] - d[j]);
            result.push_back(poly[i] + t * (poly[j] - poly[i]));
        }
    }
    return result;
}

// Split polygon into front (outside: dot > dist) and back (inside: dot < dist)
static void SplitPolygonByPlane(
    const QVector<QVector3D>& poly,
    const QVector3D& normal, float dist,
    QVector<QVector3D>& front,
    QVector<QVector3D>& back)
{
    front.clear();
    back.clear();
    if (poly.size() < 3) return;

    QVector<float> d(poly.size());
    int fc = 0, bc = 0;
    for (int i = 0; i < poly.size(); ++i)
    {
        d[i] = QVector3D::dotProduct(poly[i], normal) - dist;
        if (d[i] > CLIP_EPS) ++fc;
        else if (d[i] < -CLIP_EPS) ++bc;
    }

    if (bc == 0) { front = poly; return; }
    if (fc == 0) { back = poly;  return; }

    for (int i = 0; i < poly.size(); ++i)
    {
        int j = (i + 1) % poly.size();
        bool iF = d[i] > CLIP_EPS;
        bool iB = d[i] < -CLIP_EPS;
        bool jF = d[j] > CLIP_EPS;
        bool jB = d[j] < -CLIP_EPS;

        if (!iB) front.push_back(poly[i]);   // FRONT or ON
        if (!iF) back.push_back(poly[i]);    // BACK or ON

        if ((iF && jB) || (iB && jF))
        {
            float t = d[i] / (d[i] - d[j]);
            QVector3D mid = poly[i] + t * (poly[j] - poly[i]);
            front.push_back(mid);
            back.push_back(mid);
        }
    }
}

// ===================================================================
// Face winding generation from brush planes
// ===================================================================

// Create a large initial polygon on the given plane
static QVector<QVector3D> BaseWindingForPlane(const QVector3D& normal, float dist)
{
    // Choose an up vector not parallel to normal
    QVector3D up;
    float ax = std::abs(normal.x());
    float ay = std::abs(normal.y());
    float az = std::abs(normal.z());

    if (ax >= ay && ax >= az)
        up = QVector3D(0, 0, 1);
    else if (ay >= ax && ay >= az)
        up = QVector3D(1, 0, 0);
    else
        up = QVector3D(0, 1, 0);

    QVector3D tangent   = QVector3D::crossProduct(up, normal).normalized();
    QVector3D bitangent = QVector3D::crossProduct(normal, tangent).normalized();
    QVector3D center    = normal * dist;

    const float S = 100000.0f;
    return {
        center - tangent * S - bitangent * S,
        center + tangent * S - bitangent * S,
        center + tangent * S + bitangent * S,
        center - tangent * S + bitangent * S
    };
}

// Generate the face polygon for one plane of a brush by clipping
// a large initial winding against all other planes of the same brush.
static QVector<QVector3D> GenerateFaceWinding(
    int planeIdx, const QVector<BrushPlane>& planes)
{
    QVector<QVector3D> winding = BaseWindingForPlane(
        planes[planeIdx].normal, planes[planeIdx].dist);

    for (int i = 0; i < planes.size(); ++i)
    {
        if (i == planeIdx) continue;
        winding = ClipPolygonKeepInside(winding, planes[i].normal, planes[i].dist);
        if (winding.size() < 3) return {};
    }
    return winding;
}

// ===================================================================
// Subtract a neighbor brush from a face polygon.
// Returns the set of convex fragments that are OUTSIDE the brush
// (i.e. the visible portions).
// ===================================================================

static QVector<QVector<QVector3D>> SubtractBrushFromPolygon(
    const QVector<QVector3D>& face,
    const QVector<BrushPlane>& brushPlanes,
    const QVector3D& faceNormal)
{
    // A point is inside the brush iff it satisfies ALL half-planes.
    // A point is outside the brush iff it violates AT LEAST ONE plane.
    //
    // Strategy: iterate over the brush's planes.  For each plane, split
    // remaining fragments.  Parts on the front (outside) of this plane
    // are definitely outside the brush → visible.  Parts on the back
    // (inside) continue to the next plane.
    //
    // Special case: when a fragment is coplanar with a plane (all vertices
    // within epsilon), we check whether the face normal opposes the plane
    // normal.  Opposing normals indicate a shared internal face (should be
    // hidden), while agreeing normals indicate both faces are external
    // (should NOT be hidden by this plane).

    QVector<QVector<QVector3D>> visible;
    QVector<QVector<QVector3D>> remaining;
    remaining.push_back(face);

    for (const BrushPlane& P : brushPlanes)
    {
        QVector<QVector<QVector3D>> nextRemaining;

        for (const auto& piece : remaining)
        {
            QVector<QVector3D> front, back;
            SplitPolygonByPlane(piece, P.normal, P.dist, front, back);

            // Check for coplanar: piece went entirely to front with no back.
            // This happens when all vertices are ON or FRONT (bc == 0).
            if (front.size() >= 3 && back.size() < 3)
            {
                // Test if all vertices are actually ON the plane (coplanar)
                bool allOn = true;
                for (const auto& v : piece)
                {
                    if (std::abs(QVector3D::dotProduct(v, P.normal) - P.dist) > CLIP_EPS)
                    {
                        allOn = false;
                        break;
                    }
                }

                if (allOn)
                {
                    // Coplanar face.  If normals oppose (dot < 0), this is a
                    // shared internal face → treat as inside (continue checking).
                    // If normals agree (dot >= 0), both are external → outside.
                    if (QVector3D::dotProduct(faceNormal, P.normal) < 0.0f)
                    {
                        nextRemaining.push_back(piece);
                        continue;
                    }
                }
            }

            if (front.size() >= 3)
                visible.push_back(front);
            if (back.size() >= 3)
                nextRemaining.push_back(back);
        }

        remaining = nextRemaining;
        if (remaining.isEmpty()) break;
    }

    // 'remaining' = inside ALL planes = inside brush = hidden (discarded)
    return visible;
}

// ===================================================================
// UV computation — determines UV axis from the face normal
// ===================================================================

static void ComputeVertexUv(Vertex& v, const QVector3D& faceNormal, const BakeCube& cube)
{
    const float sWorld = 1.0f / GRID_SIZE;
    float ax = std::abs(faceNormal.x());
    float ay = std::abs(faceNormal.y());
    float az = std::abs(faceNormal.z());

    float u, w;
    const UvTransform* T;

    if (ax >= ay && ax >= az)
    {
        // X-dominant face
        T = &cube.uvX;
        u = v.position.z() * sWorld;
        w = v.position.y() * sWorld;
        if (faceNormal.x() > 0) u = -u;
    }
    else if (ay >= ax && ay >= az)
    {
        // Y-dominant face
        T = &cube.uvY;
        u = v.position.x() * sWorld;
        w = v.position.z() * sWorld;
        if (faceNormal.y() > 0) w = -w;
    }
    else
    {
        // Z-dominant face
        T = &cube.uvZ;
        u = v.position.x() * sWorld;
        w = v.position.y() * sWorld;
        if (faceNormal.z() < 0) u = -u;
    }

    v.texcoord = QVector2D(u, w) * T->scale + T->offset;
}

// ===================================================================
// Emit a convex polygon as fan-triangulated geometry
// ===================================================================

static void EmitConvexPolygon(
    const QVector<QVector3D>& poly,
    const QVector3D& normal,
    GeometryData& out,
    const BakeCube& cube)
{
    if (poly.size() < 3) return;

    auto base = static_cast<std::uint32_t>(out.vertices.size());

    for (const QVector3D& p : poly)
    {
        Vertex v;
        v.position = p;
        v.normal = normal;
        ComputeVertexUv(v, normal, cube);
        out.vertices.push_back(v);
    }

    // Fan triangulation from vertex 0
    for (int i = 1; i < poly.size() - 1; ++i)
    {
        out.indices.push_back(base);
        out.indices.push_back(base + i);
        out.indices.push_back(base + i + 1);
    }
}

// ===================================================================
// AABB overlap test (with epsilon tolerance for touching faces)
// ===================================================================

static bool AabbOverlap(
    const GreedyBaker::EntityVolume& a,
    const GreedyBaker::EntityVolume& b)
{
    return a.aabbMin[0] < b.aabbMax[0] + CLIP_EPS &&
           a.aabbMax[0] > b.aabbMin[0] - CLIP_EPS &&
           a.aabbMin[1] < b.aabbMax[1] + CLIP_EPS &&
           a.aabbMax[1] > b.aabbMin[1] - CLIP_EPS &&
           a.aabbMin[2] < b.aabbMax[2] + CLIP_EPS &&
           a.aabbMax[2] > b.aabbMin[2] - CLIP_EPS;
}

// ===================================================================
// BakePerOwner — CSG brush face clipping
//
// For each entity:
//   1. Build its brush planes (6 AABB + extra for non-cube shapes).
//   2. For each plane, generate the face polygon (clip large winding
//      against all other planes of the same brush).
//   3. For each face, subtract every overlapping neighbor brush.
//   4. Emit the remaining visible polygon fragments.
// ===================================================================

QVector<GeometryData> GreedyBaker::BakePerOwner(const ecs::Registry& registry)
{
    const QVector<BakeCube> cubes = BuildCubesFromRegistry(registry);
    QVector<GeometryData> outs(cubes.size());
    if (cubes.isEmpty()) return outs;

    // Build entity volumes and brush plane lists
    QVector<EntityVolume> volumes;
    QVector<QVector<BrushPlane>> allPlanes;
    volumes.reserve(cubes.size());
    allPlanes.reserve(cubes.size());

    for (const BakeCube& c : cubes)
    {
        EntityVolume vol = BuildEntityVolume(c);
        volumes.push_back(vol);
        allPlanes.push_back(BuildBrushPlanes(vol));
    }

    // For each entity, generate and clip faces
    for (int ci = 0; ci < cubes.size(); ++ci)
    {
        const QVector<BrushPlane>& myPlanes = allPlanes[ci];

        for (int fi = 0; fi < myPlanes.size(); ++fi)
        {
            // Generate this face's polygon
            QVector<QVector3D> winding = GenerateFaceWinding(fi, myPlanes);
            if (winding.size() < 3) continue;

            const QVector3D faceNormal = myPlanes[fi].normal;

            // Start with the full face polygon as the only visible piece
            QVector<QVector<QVector3D>> visiblePieces;
            visiblePieces.push_back(winding);

            // Clip against every overlapping neighbor
            for (int ni = 0; ni < cubes.size(); ++ni)
            {
                if (ni == ci) continue;
                if (!AabbOverlap(volumes[ci], volumes[ni])) continue;

                QVector<QVector<QVector3D>> newVisible;
                for (const auto& piece : visiblePieces)
                {
                    auto outside = SubtractBrushFromPolygon(piece, allPlanes[ni], faceNormal);
                    newVisible.append(outside);
                }
                visiblePieces = newVisible;
                if (visiblePieces.isEmpty()) break;
            }

            // Emit all surviving visible fragments
            for (const auto& piece : visiblePieces)
                EmitConvexPolygon(piece, faceNormal, outs[ci], cubes[ci]);
        }
    }

    return outs;
}

// ===================================================================
// Bake — single merged output
// ===================================================================

GeometryData GreedyBaker::Bake(const ecs::Registry& registry)
{
    QVector<GeometryData> perOwner = BakePerOwner(registry);
    GeometryData out;

    for (const GeometryData& g : perOwner)
    {
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.append(g.vertices);
        for (std::uint32_t idx : g.indices)
            out.indices.push_back(base + idx);
    }

    return out;
}
