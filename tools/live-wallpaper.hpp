#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string_view>
#include <vector>

// Read one RGB24 still from stdin and write RGB24 frames to FFmpeg.
// Both scenes use a 1600 x 900 design grid with the same OWE timings.
namespace {
constexpr int width = 2560, height = 1440, fps = 24, period = 8;
constexpr int introFrames = 132, loopFrames = period*fps;
constexpr float scale = width / 1600.f, tau = 6.2831853f;
struct RGB { unsigned char r, g, b; };
static_assert(sizeof(RGB) == 3);
using Image = std::array<RGB, width * height>;
Image plate, frame;

float sq(float x) { return x * x; }
float fade(float a, float b, float x) {
    float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return u * u * (3 - 2 * u);
}
unsigned char channel(float x) {
    return static_cast<unsigned char>(std::clamp(x + .5f, 0.f, 255.f));
}

template<class Setup, class Draw>
int render(int argc, char** argv, Setup setup, Draw draw) {
    if (argc < 2 || argc > 3) return 1;
    std::string_view scene(argv[1]);
    if (scene != "intro" && scene != "loop") return 1;
    bool intro = scene == "intro";
    int count = intro ? introFrames : loopFrames;
    int begin = argc == 3 ? std::atoi(argv[2]) : 0;
    if (begin < 0 || begin > count) return 1;
    int end = argc == 3 ? begin+1 : count;
    if (std::fread(plate.data(), sizeof(RGB), plate.size(), stdin) != plate.size()) return 1;
    setup();
    for (int i = begin; i < end; ++i) {
        int tick = intro ? i-(count-1) : i;
        float phase = float((tick+loopFrames)%loopFrames) / fps;
        draw(float(tick)/fps, phase);
        if (std::fwrite(frame.data(), sizeof(RGB), frame.size(), stdout) != frame.size()) return 1;
    }
    return 0;
}
} // namespace
