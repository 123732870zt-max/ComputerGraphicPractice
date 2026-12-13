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

    float verticalSpeed = 0.0f;
    bool grounded = true;
    bool prevSpace = false;

    void setSpawn(const Vec3& p, float y, float pi)
    {
        playerPos = p;
        yaw = y;
        pitch = CGMath::Clamp(pi, -1.48f, 1.48f);

        verticalSpeed = 0.0f;
        grounded = true;
        prevSpace = true;
    }

    void cycleMode() { thirdPerson = !thirdPerson; }
    const char* getModeName() const { return thirdPerson ? "ThirdPerson" : "FirstPerson"; }

    Vec3 getForward() const { float cp = std::cos(pitch); return Vec3(std::sin(yaw) * cp, std::sin(pitch), std::cos(yaw) * cp).normalize(); }
    Vec3 getFlatForward() const { return Vec3(std::sin(yaw), 0, std::cos(yaw)).normalize(); }
    Vec3 getFlatRight() const { return Vec3(std::cos(yaw), 0, -std::sin(yaw)).normalize(); }

    void update(Window& win, CollisionWorld& col, float dt)
    {
        // Turn the camera with relative mouse motion
        // 使用鼠标相对位移转动相机
        if (win.mouseLook)
        {
            yaw += win.mouseDeltaX * 0.0032f;

            pitch = CGMath::Clamp(
                pitch - win.mouseDeltaY * 0.0032f,
                -1.48f,
                1.48f);
        }

        win.resetMouseDelta();
        if (win.isKeyDown(VK_LEFT))  yaw -= 1.9f * dt;
        if (win.isKeyDown(VK_RIGHT)) yaw += 1.9f * dt;
        if (win.isKeyDown(VK_UP))    pitch = CGMath::Clamp(pitch + 1.3f * dt, -1.48f, 1.48f);
        if (win.isKeyDown(VK_DOWN))  pitch = CGMath::Clamp(pitch - 1.3f * dt, -1.48f, 1.48f);

        // Jump once per key press
        // 每次按下空格只起跳一次
        const bool spaceDown = win.isKeyDown(VK_SPACE);

        if (spaceDown && !prevSpace && grounded)
        {
            verticalSpeed = 8.0f;
            grounded = false;
        }

        prevSpace = spaceDown;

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

        const float oldY = playerPos.y;

        verticalSpeed -= 20.0f * dt;

        const float nextY = oldY + verticalSpeed * dt;

        // Land on the floor or the highest platform below
        // 落到地面或脚下最高的平台上
        float floorY = 0.0f;

        if (verticalSpeed <= 0.0f)
        {
            const AABB player = AABB::fromFeet(
                playerPos, 0.45f, 1.80f);

            for (const auto& c : col.colliders)
            {
                const AABB& box = c.worldBox;

                bool overlapX =
                    player.max.x > box.min.x &&
                    player.min.x < box.max.x;

                bool overlapZ =
                    player.max.z > box.min.z &&
                    player.min.z < box.max.z;

                if (overlapX && overlapZ && oldY >= box.max.y)
                {
                    floorY = std::max(
                        floorY, box.max.y + 0.001f);
                }
            }
        }

        grounded = verticalSpeed <= 0.0f &&
            nextY <= floorY;

        if (grounded)
        {
            playerPos.y = floorY;
            verticalSpeed = 0.0f;
        }
        else
        {
            playerPos.y = nextY;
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