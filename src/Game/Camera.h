#pragma once

// First and third-person interactive camera
// 第一与第三人称交互相机

#include "Core/Math.h"
#include "Core/Window.h"
#include "Game/Collision.h"
#include <cmath>

class Camera
{
public:
    bool thirdPerson = false;
    Vec3 playerPos = Vec3(0, 0, -11);
    float yaw = 0.0f, pitch = -0.08f;

    void setSpawn(const Vec3& p, float y, float pi) { playerPos = p; yaw = y; pitch = CGMath::Clamp(pi, -1.48f, 1.48f); }
    void cycleMode() { thirdPerson = !thirdPerson; }
    const char* getModeName() const { return thirdPerson ? "ThirdPerson" : "FirstPerson"; }

    Vec3 getForward() const { float cp = std::cos(pitch); return Vec3(std::sin(yaw) * cp, std::sin(pitch), std::cos(yaw) * cp).normalize(); }
    Vec3 getFlatForward() const { return Vec3(std::sin(yaw), 0, std::cos(yaw)).normalize(); }
    Vec3 getFlatRight() const { return Vec3(std::cos(yaw), 0, -std::sin(yaw)).normalize(); }

    void update(Window& win, CollisionWorld& col, float dt)
    {
        if (win.mouseButtons[1]) { yaw += win.mouseDeltaX * 0.0032f; pitch = CGMath::Clamp(pitch - win.mouseDeltaY * 0.0032f, -1.48f, 1.48f); }
        win.resetMouseDelta();
        if (win.isKeyDown(VK_LEFT))  yaw -= 1.9f * dt;
        if (win.isKeyDown(VK_RIGHT)) yaw += 1.9f * dt;
        if (win.isKeyDown(VK_UP))    pitch = CGMath::Clamp(pitch + 1.3f * dt, -1.48f, 1.48f);
        if (win.isKeyDown(VK_DOWN))  pitch = CGMath::Clamp(pitch - 1.3f * dt, -1.48f, 1.48f);

        Vec3 dir;
        if (win.isKeyDown('W')) dir += getFlatForward();
        if (win.isKeyDown('S')) dir -= getFlatForward();
        if (win.isKeyDown('D')) dir += getFlatRight();
        if (win.isKeyDown('A')) dir -= getFlatRight();
        if (dir.lengthSq() > 1e-6f)
        {
            float spd = 6.5f * (win.isKeyDown(VK_SHIFT) ? 1.75f : 1.0f);
            playerPos = col.resolveMove(playerPos, dir.normalize() * (spd * dt), 0.45f, 1.80f);
        }
    }

    Vec3 getCameraPosition(const CollisionWorld* col = nullptr) const
    {
        Vec3 eye = playerPos + Vec3(0, 1.65f, 0);
        if (!thirdPerson) return eye;
        Vec3 dst = eye - getForward() * 5.5f + Vec3(0, 0.95f, 0);
        if (dst.y < 0.6f) dst.y = 0.6f;
        if (col)
        {
            Vec3 v = dst - eye; float len = v.length(), t = 0;
            if (len > 1e-4f && col->raycastClosest(eye, v / len, len, t, 0.22f)) dst = eye + (v / len) * std::max(0.85f, t - 0.08f);
            dst.x = CGMath::Clamp(dst.x, col->minX + 0.35f, col->maxX - 0.35f);
            dst.z = CGMath::Clamp(dst.z, col->minZ + 0.35f, col->maxZ - 0.35f);
        }
        return dst;
    }

    Matrix getViewMatrix(const CollisionWorld* col = nullptr) const
    {
        Vec3 c = getCameraPosition(col);
        Vec3 tgt = thirdPerson ? (playerPos + Vec3(0, 1.48f, 0) + getForward() * 2.5f) : (c + getForward());
        return Matrix::lookAt(c, tgt, Vec3(0, 1, 0));
    }
};