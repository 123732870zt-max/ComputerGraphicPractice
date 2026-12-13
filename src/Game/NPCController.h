
#pragma once
#include "Core/Math.h"
#include "Graphics/GEMModels.h"
#include "Game/Collision.h"
#include <algorithm>
#include <cmath>
#include <string>

enum class NPCState { Idle, Attack, Roar, Dead };

class NPCController
{
public:
    Vec3 homePos, position;
    Quaternion orientation = Quaternion::Identity();

    float homeYaw = CGMath::PI, scale = 0.0052f,
        attackRadius = 3.8f, interactRadius = 10.5f;

    NPCState state = NPCState::Idle;
    AnimationInstance instance;
    int hits = 0;
    float hitFlashTimer = 0.0f, idleTimer = 0.0f;
    bool playingIdle2 = false;

    // Spawn, reset and world transforms
    // 出生、重置与世界变换
    void init(AnimatedMesh& m, const Vec3& pos, float yawRad)
    {
        homePos = pos;
        homeYaw = yawRad;
        instance.init(&m.animation, "Idle");
        reset();
    }

    void reset()
    {
        position = homePos;

        orientation = Quaternion::fromAxisAngle(
            { 0, 1, 0 }, homeYaw);

        state = NPCState::Idle;
        hits = 0;
        hitFlashTimer = idleTimer = 0.0f;
        playingIdle2 = false;

        instance.update("Idle", 0.0f, true);
    }

    AABB getWorldAABB() const
    {
        return AABB::fromFeet(position, 1.15f, 2.85f);
    }

    Matrix getWorldMatrix() const
    {
        return Matrix::translation(position) *
            (orientation * Quaternion::fromAxisAngle(
                { 0, 1, 0 }, CGMath::PI)).toMatrix() *
            Matrix::scaling(scale);
    }

    // Check interaction range
    // 检查交互距离
    bool triggerInteraction(
        const Vec3& playerPos,
        const Vec3& camPos,
        const Vec3& camFwd,
        bool raycast,
        const CollisionWorld* col)
    {
        if (state == NPCState::Dead)
            return false;

        Vec3 d = position - playerPos;
        d.y = 0;

        if (d.length() > interactRadius)
            return false;

        if (raycast)
        {
            float t = 0, wt = 0;

            if (!getWorldAABB().rayIntersect(
                camPos, camFwd, interactRadius + 6.0f, t))
                return false;

            if (col && col->raycastClosest(
                camPos, camFwd, t, wt)
                && wt < t - 0.05f)
                return false;
        }

        hitFlashTimer = 0.45f;
        idleTimer = 0;
        playingIdle2 = false;

        if (++hits >= 3)
        {
            state = NPCState::Dead;
            instance.update("death", 0.0f, true);
        }
        else
        {
            state = NPCState::Roar;
            instance.update("roar", 0.0f, true);
        }

        return true;
    }

    // Update the flash timer and turn
    // 更新闪光计时并转向
    void update(float dt, const Vec3& playerPos)
    {
        hitFlashTimer = std::max(0.0f, hitFlashTimer - dt);

        if (state == NPCState::Dead)
        {
            instance.update("death", dt);
            return;
        }

        Vec3 toP = playerPos - position;
        toP.y = 0;
        float dist = toP.length();

        auto face = [&](const Vec3& dir)
            {
                if (dir.lengthSq() > 1e-5f)
                    orientation = Quaternion::slerp(
                        orientation,
                        Quaternion::fromAxisAngle(
                            { 0, 1, 0 }, std::atan2(dir.x, dir.z)),
                        std::min(1.0f, dt * 6.0f));
            };

        // Select the animation
        // 切换动画
        std::string clip = "Idle";

        if (state == NPCState::Roar &&
            !instance.animationFinished())
        {
            face(toP);
            clip = "roar";
        }
        else if (dist <= attackRadius)
        {
            state = NPCState::Attack;
            face(toP);
            clip = "attack";
        }
        else
        {
            if (state != NPCState::Idle)
            {
                state = NPCState::Idle;
                idleTimer = 0;
                playingIdle2 = false;
            }
            else if (playingIdle2)
            {
                if (instance.animationFinished())
                {
                    playingIdle2 = false;
                    idleTimer = 0;
                }
            }
            else if ((idleTimer += dt) >= 5.0f &&
                instance.animation &&
                instance.animation->hasAnimation("idle2"))
            {
                playingIdle2 = true;
                idleTimer = 0;
            }

            clip = playingIdle2 ? "idle2" : "Idle";
        }

        if (state != NPCState::Idle)
        {
            idleTimer = 0;
            playingIdle2 = false;
        }

        instance.update(clip, dt);
    }
};
