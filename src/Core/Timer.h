#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>

// Delta-time timer 
// 帧间隔计时器
class Timer
{
public:
    Timer()
    {
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&last);
    }

    float dt(float maxDelta = 0.1f)
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double sec = static_cast<double>(now.QuadPart - last.QuadPart) / static_cast<double>(freq.QuadPart);
        last = now;
        if (sec < 0.0) sec = 0.0;
        if (sec > maxDelta) sec = maxDelta;
        return static_cast<float>(sec);
    }

private:
    LARGE_INTEGER freq{};
    LARGE_INTEGER last{};
};


// Record per-frame timing/draw-call stats
// 记录逐帧耗时

class FrameLogger
{
public:
    struct Sample
    {
        int frame;
        int dc;
        float ms;
        float fps;
    };

    bool recording = false;
    std::vector<Sample> samples;

    void start()
    {
        samples.clear();
        samples.reserve(1024);
        recording = true;
    }

    void record(float dt, int drawCalls)
    {
        if (recording && dt > 1e-6f)
        {
            samples.push_back({ static_cast<int>(samples.size()), drawCalls, dt * 1000.0f, 1.0f / dt });
        }
    }

    bool stopAndExportCSV(const std::string& path)
    {
        recording = false;
        std::ofstream out(path);
        if (samples.empty() || !out.is_open()) return false;
        out << "Frame,FrameMs,FPS,DrawCalls\n" << std::fixed << std::setprecision(3);
        for (const auto& s : samples)
        {
            out << s.frame << "," << s.ms << "," << s.fps << "," << s.dc << "\n";
        }
        return true;
    }
};