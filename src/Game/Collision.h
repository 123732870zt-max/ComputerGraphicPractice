#pragma once

// Headers, AABB 
// 头文件, AABB 包围盒和射线求交
#include "Core/Math.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <vector>

struct AABB
{
    Vec3 min, max;
    AABB() = default;
    AABB(const Vec3& lo, const Vec3& hi) : min(lo), max(hi) {}

    Vec3 center() const { return (min + max) * 0.5f; }
    Vec3 size() const { return max - min; }

    bool intersects(const AABB& o) const
    {
        return min.x <= o.max.x && max.x >= o.min.x &&
            min.y <= o.max.y && max.y >= o.min.y &&
            min.z <= o.max.z && max.z >= o.min.z;
    }

    static AABB fromFeet(const Vec3& p, float r, float h)
    {
        return { { p.x - r, p.y, p.z - r }, { p.x + r, p.y + h, p.z + r } };
    }

    static AABB transformByMatrix(const AABB& b, const Matrix& m)
    {
        Vec3 lo(FLT_MAX, FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        for (int i = 0; i < 8; ++i)
        {
            Vec3 p = m.mulPoint({ (i & 1) ? b.max.x : b.min.x, (i & 2) ? b.max.y : b.min.y, (i & 4) ? b.max.z : b.min.z });
            lo = Vec3::Min(lo, p);
            hi = Vec3::Max(hi, p);
        }
        return { lo, hi };
    }

    bool rayIntersect(const Vec3& o, const Vec3& d, float maxD, float& outT) const
    {
        float t0 = 0.0f, t1 = maxD;
        for (int a = 0; a < 3; ++a)
        {
            if (std::fabs(d.v[a]) < 1e-8f)
            {
                if (o.v[a] < min.v[a] || o.v[a] > max.v[a]) return false;
            }
            else
            {
                float inv = 1.0f / d.v[a];
                float s0 = (min.v[a] - o.v[a]) * inv;
                float s1 = (max.v[a] - o.v[a]) * inv;
                if (s0 > s1) std::swap(s0, s1);
                t0 = std::max(t0, s0);
                t1 = std::min(t1, s1);
                if (t0 > t1) return false;
            }
        }
        outT = t0;
        return true;
    }
};

// Collider and CollisionWorld 
// 碰撞
struct Collider { AABB worldBox; std::string tag; bool activeHit = false; };

class CollisionWorld
{
public:
    std::vector<Collider> colliders;
    float minX = -30.0f, maxX = 30.0f, minZ = -30.0f, maxZ = 30.0f;

    void clear() { colliders.clear(); }
    void setArenaBounds(float x0, float x1, float z0, float z1) { minX = x0; maxX = x1; minZ = z0; maxZ = z1; }
    void addCollider(const AABB& b, const std::string& tag = "") { colliders.push_back({ b, tag, false }); }
    void resetHitFlags() { for (auto& c : colliders) c.activeHit = false; }

    Vec3 resolveMove(const Vec3& feet, const Vec3& delta, float r, float h, bool trackHits = true)
    {
        if (trackHits) resetHitFlags();
        Vec3 pos = feet;
        resolveAxis(pos, pos.x, delta.x, minX, maxX, r, h, trackHits);
        resolveAxis(pos, pos.z, delta.z, minZ, maxZ, r, h, trackHits);
        return pos;
    }

    bool raycastClosest(const Vec3& o, const Vec3& d, float maxD, float& outT, float pad = 0.0f) const
    {
        bool hit = false;
        float best = maxD;
        Vec3 p(pad, pad, pad);
        for (const auto& c : colliders)
        {
            AABB b = (pad > 0.0f) ? AABB(c.worldBox.min - p, c.worldBox.max + p) : c.worldBox;
            float t = 0.0f;
            if (b.rayIntersect(o, d, best, t) && t >= 0.0f && t <= best) { best = t; hit = true; }
        }
        if (hit) outT = best;
        return hit;
    }

private:
    void resolveAxis(Vec3& pos, float& coord, float step, float lo, float hi, float r, float h, bool trackHits)
    {
        float prev = coord;
        coord = CGMath::Clamp(coord + step, lo + r, hi - r);
        AABB box = AABB::fromFeet(pos, r, h);
        bool hit = false;
        for (auto& c : colliders)
        {
            if (box.intersects(c.worldBox))
            {
                hit = true;
                if (trackHits) c.activeHit = true;
            }
        }
        if (hit) coord = prev;
    }
};

// Six-plane DirectX view frustum extraction, AABB culling 
// 六平面视锥提取和AABB 视锥剔除
struct Frustum
{
    Vec4 planes[6];

    static Frustum fromViewProj(const Matrix& vp)
    {
        Frustum f;
        f.planes[0] = { vp.a[3][0] + vp.a[0][0], vp.a[3][1] + vp.a[0][1], vp.a[3][2] + vp.a[0][2], vp.a[3][3] + vp.a[0][3] };
        f.planes[1] = { vp.a[3][0] - vp.a[0][0], vp.a[3][1] - vp.a[0][1], vp.a[3][2] - vp.a[0][2], vp.a[3][3] - vp.a[0][3] };
        f.planes[2] = { vp.a[3][0] + vp.a[1][0], vp.a[3][1] + vp.a[1][1], vp.a[3][2] + vp.a[1][2], vp.a[3][3] + vp.a[1][3] };
        f.planes[3] = { vp.a[3][0] - vp.a[1][0], vp.a[3][1] - vp.a[1][1], vp.a[3][2] - vp.a[1][2], vp.a[3][3] - vp.a[1][3] };
        f.planes[4] = { vp.a[2][0],              vp.a[2][1],              vp.a[2][2],              vp.a[2][3] };
        f.planes[5] = { vp.a[3][0] - vp.a[2][0], vp.a[3][1] - vp.a[2][1], vp.a[3][2] - vp.a[2][2], vp.a[3][3] - vp.a[2][3] };
        for (auto& pl : f.planes)
        {
            float l = pl.xyz().length();
            if (l > 1e-8f) { pl.x /= l; pl.y /= l; pl.z /= l; pl.w /= l; }
        }
        return f;
    }

    bool intersectsAABB(const AABB& b) const
    {
        for (const auto& p : planes)
        {
            float x = (p.x >= 0.0f) ? b.max.x : b.min.x;
            float y = (p.y >= 0.0f) ? b.max.y : b.min.y;
            float z = (p.z >= 0.0f) ? b.max.z : b.min.z;
            if (p.x * x + p.y * y + p.z * z + p.w < 0.0f) return false;
        }
        return true;
    }
};