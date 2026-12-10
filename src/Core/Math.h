#pragma once
#include <algorithm>
#include <cmath>

// Math constants
// 常用数学常量
namespace CGMath
{
    constexpr float PI = 3.14159265358979323846f;
    constexpr float TWO_PI = 6.28318530717958647692f;
    constexpr float DEG2RAD = PI / 180.0f;

    template <typename T> inline T Clamp(T v, T lo, T hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }
    template <typename T> inline T Lerp(const T& a, const T& b, float t) { return a * (1.0f - t) + b * t; }
}

// 3D vector
// 三维向量

class Vec3
{
public:
    union { float v[3]; struct { float x, y, z; }; };

    Vec3() : x(0), y(0), z(0) {}
    Vec3(float _x, float _y, float _z) : x(_x), y(_y), z(_z) {}

    Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator-() const { return { -x, -y, -z }; }
    Vec3 operator*(const Vec3& o) const { return { x * o.x, y * o.y, z * o.z }; }
    Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
    Vec3 operator/(float s) const { float inv = 1.0f / s; return { x * inv, y * inv, z * inv }; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }

    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }
    Vec3 normalize() const { float l = length(); return (l > 1e-8f) ? (*this / l) : Vec3(); }
    float normalize_GetLength() { float l = length(); if (l > 1e-8f) *this *= (1.0f / l); return l; }

    float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 Cross(const Vec3& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
    static float Dot(const Vec3& a, const Vec3& b) { return a.Dot(b); }
    static Vec3 Cross(const Vec3& a, const Vec3& b) { return a.Cross(b); }
    static Vec3 Min(const Vec3& a, const Vec3& b) { return { std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z) }; }
    static Vec3 Max(const Vec3& a, const Vec3& b) { return { std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z) }; }
};
inline Vec3 operator*(float s, const Vec3& v) { return v * s; }



// 4D vector 
// 四维向量
class Vec4
{
public:
    union { float v[4]; struct { float x, y, z, w; }; };
    Vec4() : x(0), y(0), z(0), w(1) {}
    Vec4(float _x, float _y, float _z, float _w) : x(_x), y(_y), z(_z), w(_w) {}
    Vec4(const Vec3& vec, float _w) : x(vec.x), y(vec.y), z(vec.z), w(_w) {}
    Vec3 xyz() const { return { x, y, z }; }
};

// RGBA colour 
// RGBA 颜色封装

class Colour
{
public:
    float r = 0, g = 0, b = 0, a = 1;
    Colour() = default;
    Colour(float _r, float _g, float _b, float _a = 1.0f) : r(_r), g(_g), b(_b), a(_a) {}
    Colour(unsigned char _r, unsigned char _g, unsigned char _b, unsigned char _a = 255)
        : r(_r / 255.0f), g(_g / 255.0f), b(_b / 255.0f), a(_a / 255.0f) {
    }
};



// 4x4 row-major matrix (transforms, lookAt, perspective, orthographic, inverse)
// 4x4 行主序矩阵（仿射变换、视图/透视/正交投影与求逆）

class Matrix
{
public:
    union { float a[4][4]; float m[16]; };

    Matrix() { identity(); }
    float& operator[](int i) { return m[i]; }
    const float& operator[](int i) const { return m[i]; }

    void identity() { for (int i = 0; i < 16; ++i) m[i] = 0.0f; a[0][0] = a[1][1] = a[2][2] = a[3][3] = 1.0f; }
    static Matrix Identity() { return Matrix(); }

    static Matrix translation(const Vec3& v) { Matrix r; r.a[0][3] = v.x; r.a[1][3] = v.y; r.a[2][3] = v.z; return r; }
    static Matrix scaling(const Vec3& v) { Matrix r; r.a[0][0] = v.x; r.a[1][1] = v.y; r.a[2][2] = v.z; return r; }
    static Matrix scaling(float s) { return scaling({ s, s, s }); }

    static Matrix rotationX(float rad) { Matrix r; float c = std::cos(rad), s = std::sin(rad); r.a[1][1] = c; r.a[1][2] = -s; r.a[2][1] = s; r.a[2][2] = c; return r; }
    static Matrix rotationY(float rad) { Matrix r; float c = std::cos(rad), s = std::sin(rad); r.a[0][0] = c; r.a[0][2] = s; r.a[2][0] = -s; r.a[2][2] = c; return r; }
    static Matrix rotationZ(float rad) { Matrix r; float c = std::cos(rad), s = std::sin(rad); r.a[0][0] = c; r.a[0][1] = -s; r.a[1][0] = s; r.a[1][1] = c; return r; }

    static Matrix lookAt(const Vec3& from, const Vec3& to, const Vec3& up)
    {
        Vec3 dir = (to - from).normalize();
        Vec3 right = Vec3::Cross(up, dir).normalize();
        Vec3 upC = Vec3::Cross(dir, right).normalize();
        Matrix r;
        r.a[0][0] = right.x; r.a[0][1] = right.y; r.a[0][2] = right.z; r.a[0][3] = -Vec3::Dot(right, from);
        r.a[1][0] = upC.x;   r.a[1][1] = upC.y;   r.a[1][2] = upC.z;   r.a[1][3] = -Vec3::Dot(upC, from);
        r.a[2][0] = dir.x;   r.a[2][1] = dir.y;   r.a[2][2] = dir.z;   r.a[2][3] = -Vec3::Dot(dir, from);
        return r;
    }

    static Matrix perspective(float nearZ, float farZ, float aspect, float fovDeg)
    {
        Matrix r; for (float& x : r.m) x = 0.0f;
        float ys = 1.0f / std::tan(fovDeg * CGMath::DEG2RAD * 0.5f), q = farZ / (farZ - nearZ);
        r.a[0][0] = ys / aspect; r.a[1][1] = ys;
        r.a[2][2] = q; r.a[2][3] = -q * nearZ;
        r.a[3][2] = 1.0f;
        return r;
    }

    static Matrix orthographic(float w, float h, float nearZ, float farZ)
    {
        Matrix r; for (float& x : r.m) x = 0.0f;
        r.a[0][0] = 2.0f / w; r.a[1][1] = 2.0f / h;
        r.a[2][2] = 1.0f / (farZ - nearZ); r.a[2][3] = -nearZ / (farZ - nearZ);
        r.a[3][3] = 1.0f;
        return r;
    }

    Matrix mul(const Matrix& o) const
    {
        Matrix ret;
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                ret.a[r][c] = a[r][0] * o.a[0][c] + a[r][1] * o.a[1][c] + a[r][2] * o.a[2][c] + a[r][3] * o.a[3][c];
        return ret;
    }
    Matrix operator*(const Matrix& o) const { return mul(o); }

    Vec3 mulPoint(const Vec3& v) const { return { v.x * m[0] + v.y * m[1] + v.z * m[2] + m[3], v.x * m[4] + v.y * m[5] + v.z * m[6] + m[7], v.x * m[8] + v.y * m[9] + v.z * m[10] + m[11] }; }
    Vec3 mulVec(const Vec3& v) const { return { v.x * m[0] + v.y * m[1] + v.z * m[2], v.x * m[4] + v.y * m[5] + v.z * m[6], v.x * m[8] + v.y * m[9] + v.z * m[10] }; }

    Matrix transpose() const
    {
        Matrix t;
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) t.a[r][c] = a[c][r];
        return t;
    }

    Matrix invert() const
    {
        Matrix inv;
        inv.m[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
        inv.m[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
        inv.m[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
        inv.m[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
        inv.m[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
        inv.m[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
        inv.m[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
        inv.m[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
        inv.m[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
        inv.m[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
        inv.m[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
        inv.m[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
        inv.m[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
        inv.m[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
        inv.m[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
        inv.m[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
        float det = m[0] * inv.m[0] + m[1] * inv.m[4] + m[2] * inv.m[8] + m[3] * inv.m[12];
        if (std::fabs(det) < 1e-8f) return Identity();
        float invDet = 1.0f / det;
        for (float& x : inv.m) x *= invDet;
        return inv;
    }
};


// Unit quaternion 
// 单位四元数

class Quaternion
{
public:
    union { float q[4]; struct { float x, y, z, w; }; struct { float a, b, c, d; }; };

    Quaternion() : x(0), y(0), z(0), w(1) {}
    Quaternion(float _x, float _y, float _z, float _w) : x(_x), y(_y), z(_z), w(_w) {}

    static Quaternion Identity() { return { 0, 0, 0, 1 }; }
    static Quaternion fromAxisAngle(const Vec3& axis, float rad)
    {
        Vec3 n = axis.normalize(); float s = std::sin(rad * 0.5f);
        return Quaternion(n.x * s, n.y * s, n.z * s, std::cos(rad * 0.5f)).normalize();
    }

    Quaternion normalize() const
    {
        float len = std::sqrt(x * x + y * y + z * z + w * w);
        return (len > 1e-8f) ? Quaternion(x / len, y / len, z / len, w / len) : Identity();
    }

    Quaternion operator*(const Quaternion& o) const
    {
        return { w * o.x + x * o.w + y * o.z - z * o.y, w * o.y - x * o.z + y * o.w + z * o.x,
                 w * o.z + x * o.y - y * o.x + z * o.w, w * o.w - x * o.x - y * o.y - z * o.z };
    }

    static Quaternion slerp(const Quaternion& q0, const Quaternion& q1, float t)
    {
        Quaternion p = q0.normalize(), r = q1.normalize();
        float dot = p.x * r.x + p.y * r.y + p.z * r.z + p.w * r.w;
        if (dot < 0.0f) { r = { -r.x, -r.y, -r.z, -r.w }; dot = -dot; }
        if (dot > 0.9995f) return Quaternion(p.x + t * (r.x - p.x), p.y + t * (r.y - p.y), p.z + t * (r.z - p.z), p.w + t * (r.w - p.w)).normalize();
        float th = std::acos(CGMath::Clamp(dot, -1.0f, 1.0f)), invS = 1.0f / std::sin(th);
        float w0 = std::sin((1.0f - t) * th) * invS, w1 = std::sin(t * th) * invS;
        return Quaternion(p.x * w0 + r.x * w1, p.y * w0 + r.y * w1, p.z * w0 + r.z * w1, p.w * w0 + r.w * w1).normalize();
    }

    Matrix toMatrix() const
    {
        Quaternion n = normalize();
        float aa = n.a * n.a, ab = n.a * n.b, ac = n.a * n.c, bb = n.b * n.b, bc = n.b * n.c, cc = n.c * n.c;
        float da = n.d * n.a, db = n.d * n.b, dc = n.d * n.c;
        Matrix m;
        m[0] = 1 - 2 * (bb + cc); m[1] = 2 * (ab - dc);     m[2] = 2 * (ac + db);     m[3] = 0;
        m[4] = 2 * (ab + dc);     m[5] = 1 - 2 * (aa + cc); m[6] = 2 * (bc - da);     m[7] = 0;
        m[8] = 2 * (ac - db);     m[9] = 2 * (bc + da);     m[10] = 1 - 2 * (aa + bb); m[11] = 0;
        m[12] = m[13] = m[14] = 0; m[15] = 1;
        return m;
    }
};

// Orthonormal tangent-space frame 
// 正交切线空间坐标系

class ShadingFrame
{
public:
    Vec3 tangent, bitangent, normal;
    void fromNormal(const Vec3& n)
    {
        normal = n.normalize();
        Vec3 h = (std::fabs(normal.x) < 0.9f) ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
        tangent = Vec3::Cross(h, normal).normalize();
        bitangent = Vec3::Cross(normal, tangent).normalize();
    }
};