// Skeleton and animation frames
// 骨架与动画关键帧
#pragma once
#include "Core/Math.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

struct Bone
{
    std::string name;
    Matrix offset;
    int parentIndex = -1;
};

struct Skeleton
{
    std::vector<Bone> bones;
    Matrix globalInverse;
};

struct AnimationFrame
{
    std::vector<Vec3> positions;
    std::vector<Quaternion> rotations;
    std::vector<Vec3> scales;
};

// Clip timing and interpolation
// 动画片段计时与插值
class AnimationSequence
{
public:
    std::vector<AnimationFrame> frames;
    float ticksPerSecond = 24.0f;
    bool looping = true;

    Vec3 interpolate(const Vec3& p1, const Vec3& p2, float t) const
    {
        return (p1 * (1.0f - t)) + (p2 * t);
    }

    Quaternion interpolate(const Quaternion& q1, const Quaternion& q2, float t) const
    {
        return Quaternion::slerp(q1, q2, t);
    }

    float duration() const
    {
        if (frames.empty() || ticksPerSecond <= 1e-5f)
            return 0.0f;

        return (float)frames.size() / ticksPerSecond;
    }

    int nextFrame(int frame) const
    {
        return std::min(
            frame + 1,
            std::max(0, (int)frames.size() - 1));
    }

    void calcFrame(float t, int& frame, float& interpolationFact) const
    {
        if (frames.empty())
        {
            frame = 0;
            interpolationFact = 0.0f;
            return;
        }

        interpolationFact = t * ticksPerSecond;
        frame = (int)std::floor(interpolationFact);
        interpolationFact = interpolationFact - (float)frame;

        int last = (int)frames.size() - 1;

        if (frame >= last)
        {
            frame = last;
            interpolationFact = 0.0f;
        }
        else if (frame < 0)
        {
            frame = 0;
            interpolationFact = 0.0f;
        }
    }

    // Compose the pose
    // 计算全局姿态
    Matrix interpolateBoneToGlobal(
        Matrix* matrices,
        int baseFrame,
        float interpolationFact,
        const Skeleton* skeleton,
        int boneIndex) const
    {
        int next = nextFrame(baseFrame);

        Matrix scale = Matrix::scaling(
            interpolate(
                frames[baseFrame].scales[boneIndex],
                frames[next].scales[boneIndex],
                interpolationFact));

        Matrix rotation = interpolate(
            frames[baseFrame].rotations[boneIndex],
            frames[next].rotations[boneIndex],
            interpolationFact).toMatrix();

        Matrix translation = Matrix::translation(
            interpolate(
                frames[baseFrame].positions[boneIndex],
                frames[next].positions[boneIndex],
                interpolationFact));

        Matrix local = translation * rotation * scale;

        int parent = skeleton->bones[boneIndex].parentIndex;

        if (parent > -1 &&
            parent < (int)skeleton->bones.size())
        {
            return matrices[parent] * local;
        }

        return local;
    }
};

// Shared clips
// 共享动画片段
class Animation
{
public:
    std::map<std::string, AnimationSequence> animations;
    Skeleton skeleton;

    int bonesSize() const
    {
        return (int)skeleton.bones.size();
    }

    bool hasAnimation(const std::string& name) const
    {
        return animations.find(name) != animations.end();
    }

    void calcFrame(
        const std::string& name,
        float t,
        int& frame,
        float& interpolationFact) const
    {
        auto it = animations.find(name);

        if (it != animations.end())
            it->second.calcFrame(t, frame, interpolationFact);
    }

    Matrix interpolateBoneToGlobal(
        const std::string& name,
        Matrix* matrices,
        int baseFrame,
        float interpolationFact,
        int boneIndex) const
    {
        return animations.at(name).interpolateBoneToGlobal(
            matrices,
            baseFrame,
            interpolationFact,
            &skeleton,
            boneIndex);
    }

    void calcFinalTransforms(Matrix* matrices) const
    {
        int n = std::min(bonesSize(), 256);

        for (int i = 0; i < n; ++i)
        {
            matrices[i] =
                skeleton.globalInverse *
                matrices[i] *
                skeleton.bones[i].offset;
        }
    }
};

// Play state
// 播放状态
class AnimationInstance
{
public:
    Animation* animation = nullptr;
    std::string currentAnimation;
    float t = 0.0f;
    Matrix matrices[256];

    void init(Animation* anim, const std::string& clip = "")
    {
        animation = anim;
        currentAnimation = clip;
        t = 0.0f;

        for (int i = 0; i < 256; ++i)
            matrices[i].identity();
    }

    void resetAnimationTime()
    {
        t = 0.0f;
    }

    bool animationFinished() const
    {
        if (!animation)
            return true;

        auto it = animation->animations.find(currentAnimation);

        if (it == animation->animations.end())
            return true;

        return t >= it->second.duration();
    }

    // Update the pose
    // 更新姿态
    void update(
        const std::string& name,
        float dt,
        bool restart = false)
    {
        if (!animation || !animation->hasAnimation(name))
            return;

        if (name == currentAnimation && !restart)
        {
            t += dt;
        }
        else
        {
            currentAnimation = name;
            t = 0.0f;
        }

        const AnimationSequence& seq =
            animation->animations[currentAnimation];

        if (animationFinished())
        {
            if (seq.looping)
                resetAnimationTime();
            else
                t = seq.duration();
        }

        int frame = 0;
        float interpolationFact = 0.0f;

        animation->calcFrame(
            currentAnimation,
            t,
            frame,
            interpolationFact);

        int n = std::min(animation->bonesSize(), 256);

        for (int i = 0; i < n; ++i)
        {
            matrices[i] =
                animation->interpolateBoneToGlobal(
                    currentAnimation,
                    matrices,
                    frame,
                    interpolationFact,
                    i);
        }

        animation->calcFinalTransforms(matrices);
    }
};
