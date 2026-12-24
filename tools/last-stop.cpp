// Offline renderer for 08-last-stop.webp. Read one RGB24 plate from stdin
// and stream frames to FFmpeg. All scene measurements use a 1600 x 900 view.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace {
constexpr int width = 2560, height = 1440;
constexpr float scale = width / 1600.f, fps = 24, period = 8, tau = 6.2831853f;
constexpr float horizon = 515, eyeHeight = 1.58f;
struct RGB { unsigned char r, g, b; };
static_assert(sizeof(RGB) == 3);
using Image = std::array<RGB, width * height>;
Image plate, frame;
std::mt19937 rng(80624);

float random(float lo, float hi) {
    return lo + (hi - lo) * (rng() / 4294967296.f);
}
float sq(float x) { return x * x; }
float fade(float a, float b, float x) {
    float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return u * u * (3 - 2 * u);
}
unsigned char channel(float x) {
    return static_cast<unsigned char>(std::clamp(x + .5f, 0.f, 255.f));
}
void glint(RGB& p, float value, float amber) {
    p = {channel(p.r + value * (.91f + .39f * amber)),
         channel(p.g + value * (.98f - .10f * amber)),
         channel(p.b + value * (1.06f - .64f * amber))};
}

// The starter catches once before the lamp warms up. The last intro sample
// and the first loop sample use exactly the same light and particle phase.
float light(float t, float phase) {
    float a = tau * phase / period;
    float flicker = 1 + .015f * std::sin(3*a) + .009f * std::sin(8*a)
                    - .09f * std::exp(-sq((phase - 3.45f) / .12f))
                    - .04f * std::exp(-sq((phase - 6.1f) / .19f));
    float start = t + 131.f / fps;
    float strike = .52f * fade(.75f, .9f, start) * (1 - fade(.98f, 1.19f, start));
    float warm = .75f * fade(1.28f, 1.51f, start) + .25f * fade(1.51f, 2.6f, start);
    return (strike + warm) * flicker;
}

float lampPool(float x, float y) {
    return std::exp(-sq((x - 346) / 170) - sq((y - 507) / 200));
}
float reflection(float x, float y) {
    return std::exp(-sq((x - 404 + .75f * (y - 824)) / 137));
}
bool road(float x, float y) {
    return y > std::max(756.f, 916.f - .22f*x) && x < 1270 + .61f*(y - 755)
        && sq((x - 1170) / 87) + sq((y - 830) / 15) > 1;
}

struct Spill { int pixel; float r, g, b; };
struct Water { int pixel; float x, y, mask, amber; bool sea; };
struct Beacon { int pixel; float strength, phase; };
std::vector<Spill> spill;
std::vector<Water> water;
std::vector<Beacon> lights;

void measureScene() {
    for (int i = 0; i < width * height; ++i) {
        float x = (i % width) / scale, y = (i / width) / scale;
        RGB p = plate[i];
        if (x > 105 && x < 710 && y > 300) {
            // Estimate the cold, unlit material under the warm spill. The
            // display itself emits light, while the wall and wet road reflect it.
            float warm = fade(.04f, .47f, (p.r - p.b) / (p.r + 1.f));
            float mask = fade(105, 195, x) * fade(710, 510, x) * fade(300, 350, y);
            float window = fade(296, 304, x) * fade(377, 369, x)
                         * fade(411, 430, y) * fade(574, 563, y);
            float ambient = p.b * (.69f - .39f * window);
            float f = warm * mask;
            float halo = lampPool(x, y) * fade(710, 505, x) * fade(105, 205, x);
            if (f > .01f || halo > .02f)
                spill.push_back({i, f*(p.r - ambient*.92f) + halo*4,
                                    f*(p.g - ambient), f*(p.b - ambient*1.09f)});
        }
        if (y > 504 && y < 520 && x > 789 && x < 1155 && p.r > p.b + 8) {
            float beacon = x > 1136 ? 1.f : .22f;
            lights.push_back({i, (p.r - p.b) * beacon, std::floor(x / 6) * 2.23f});
        }
        // The distant bay narrows between the foliage and the roofs.
        if (y > 520 && y < 681 && x > 768 && x < 1248) {
            float left = 765 + 134*fade(534, 598, y) + 44*fade(626, 682, y);
            float right = 1246 - 144*fade(546, 614, y) - 106*fade(627, 673, y);
            float mask = fade(left, left+25, x) * fade(right, right-22, x)
                       * fade(520, 529, y) * fade(681, 658, y) * fade(49, 83, p.g);
            if (mask > 0) water.push_back({i, x, y, mask, 0, true});
        }
        if (road(x, y)) {
            float amber = reflection(x, y);
            float mask = fade(25, 95, p.g) * (.85f + .35f*amber);
            if (mask > 0) water.push_back({i, x, y, mask, amber, false});
        }
    }
}

void illuminate(float phase, float lamp) {
    for (const auto& s : spill) {
        RGB& p = frame[s.pixel];
        p = {channel(p.r + (lamp-1)*s.r), channel(p.g + (lamp-1)*s.g),
             channel(p.b + (lamp-1)*s.b)};
    }
    float a = tau * phase / period;
    for (const auto& b : lights) {
        float twinkle = .57f*std::sin(b.phase + 3*a) + .36f*std::sin(5*a - b.phase);
        glint(frame[b.pixel], b.strength * twinkle, .75f);
    }
    // Three crossing wave trains with integer cycle counts modulate the
    // reflected sky and pier lights without moving the coastline.
    for (const auto& w : water) {
        float x = w.x, y = w.y;
        float u = std::sin(.066f*x + .96f*y - 7*a);
        float v = std::sin(.132f*x - 1.44f*y + 11*a + .9f*u);
        float ripple = std::sin(.037f*x + .47f*y - 4*a + .6f*v);
        float value = w.mask * (u + v + ripple);
        if (w.sea) {
            glint(frame[w.pixel], value * (3.8f + 2.6f*ripple), .05f);
        } else {
            glint(frame[w.pixel], value * (4 + 4*w.amber*lamp) * (1-w.amber*(1-lamp)),
                  w.amber*lamp);
        }
    }
}

// A short tapered exposure. Coverage varies continuously with subpixel x.
void streak(float x, float y, float length, float slope, float radius,
            float glow, float amber, bool distant = false) {
    float end = y*scale, h = length*scale;
    int first = std::max(0, int(end-h)), last = std::min(height-1, int(end));
    for (int row = first; row <= last; ++row) {
        float d = end-row;
        float center = x*scale - d*slope;
        float value = glow * std::clamp(1.24f - sq(2*d/h - 1), 0.f, 1.f);
        for (int col = int(center-radius); col <= center+radius; ++col) {
            if (col < 0 || col >= width) continue;
            float cover = std::max(0.f, 1.f - std::abs(col-center)/radius);
            int i = row*width + col;
            if (distant) cover *= fade(27, 64, plate[i].g);
            glint(frame[i], value*cover, amber);
        }
    }
}

struct Drop {
    float x, y, hit, speed, slope, radius, glow;
    bool distant;
};
std::vector<Drop> rain;

void seedRain() {
    // The projected height below the horizon gives the image scale in px/m
    // on the ground. A nearby drop crosses the frame faster and blurs more.
    for (int i = 0; i < 15400; ++i) {
        bool distant = i < 3800;
        float y = distant ? random(571, 689) : random(751, 1040);
        float ppm = (y-horizon) / eyeHeight;
        float speed = random(4.3f, 6.9f)*ppm;
        float size = fade(160, 328, ppm);
        float glow = random(7, 29) * (distant ? .55f : 1.f - size*.35f);
        rain.push_back({random(-260, 1760), y, random(0, period), speed,
                        random(-.158f, -.081f), .93f + size*1.28f, glow, distant});
    }
}

// Draw an expanding wave front on the road plane. Opposite sides of the
// ring catch and occlude light. Break the highlights up on rough asphalt.
void ring(float x, float y, float age, float size, float lamp) {
    float life = age / (.84f*size);
    if (life >= 1) return;
    float ppm = (y-horizon) / eyeHeight;
    float radius = ppm * size * (.012f + .13f*life*(1.7f - .7f*life));
    float amber = reflection(x, y) * lamp;
    float value = (43 + 40*amber) * (1-life) * (1-life*life) * size;
    int first = std::max(0, int(std::ceil((x-radius)*scale)));
    int last = std::min(width-1, int((x+radius)*scale));
    for (int col = first; col <= last; ++col) {
        float u = (col/scale - x)/radius;
        float v = std::sqrt(std::max(0.f, 1 - u*u));
        float dy = v*radius*(y-horizon)/1370;
        for (int side : {-1, 1}) {
            float row = (y + side*dy)*scale;
            if (row < 1 || row >= height-2) continue;
            float shine = value*v*(.73f + .27f*std::sin(7*u + x + 2*side));
            if (side < 0) shine *= -.48f;
            for (int j = int(row)-1; j <= int(row)+2; ++j) {
                float cover = std::max(0.f, 1 - std::abs(j-row)/1.45f);
                glint(frame[j*width + col], shine*cover, amber);
            }
        }
    }
    if (age < .14f) {
        // Small jets leave the impact in opposite directions under gravity.
        for (int dir : {-1, 1}) {
            float dx = dir * (.34f*age + .006f) * ppm * size;
            float dy = (.8f*age - 4.905f*age*age) * ppm * size;
            streak(x+dx, y-dy, 2*size, -.35f*dir, 1.36f, value*1.3f, amber);
        }
    }
}

float elapsed(float phase, float hit) {
    float age = phase - hit;
    if (age < -period/2) age += period;
    if (age > period/2) age -= period;
    return age;
}

void rainfall(float phase, float lamp) {
    for (const auto& d : rain) {
        float age = elapsed(phase, d.hit);
        if (age > 0) {
            if (age < .85f && road(d.x, d.y) && d.y < 908 && d.glow > 15)
                ring(d.x, d.y, age, .4f + .6f*d.glow/29, lamp);
            continue;
        }
        float y = d.y + d.speed*age;
        if (y < 0) continue;
        float slope = d.slope + .03f*std::sin(tau*d.hit/period + .0017f*d.x);
        float x = d.x + slope*d.speed*age;
        float lit = d.distant ? 0 : lampPool(x, y)*lamp;
        float glow = d.glow*(1 + 2.6f*lit);
        streak(x, y, d.speed*.019f, slope, d.radius, glow, lit, d.distant);
    }
    // Drops gather on three points along the eave, then accelerate from
    // rest and strike the road. Each impact drives its own larger ripple.
    for (int k = 0; k < 3; ++k) {
        float x = 455 + 64*k, y = 379 + 12*k;
        float ground = 825 - 18*k;
        float accel = 9.81f*(ground-horizon)/eyeHeight;
        float fall = std::sqrt(2*(ground-y)/accel);
        for (int n = 0; n < 8-k; ++n) {
            float hit = (n + .38f + .27f*std::sin(5*n + 2*k))*period/(8-k);
            float age = elapsed(phase, hit);
            if (age < -fall || age > 1.25f) continue;
            if (age >= 0) {
                ring(x-12, ground, age, 1.48f, lamp);
            } else {
                float t = age+fall;
                float lit = lampPool(x, y + .5f*accel*t*t)*lamp;
                streak(x-12*sq(t/fall), y + .5f*accel*t*t, 2+t*accel*.011f,
                       -.03f, 1.8f, 54 + lit*54, lit);
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) return 1;
    bool intro = argv[1][0] == 'i';
    int count = intro ? 132 : 192;
    int begin = argc == 3 ? std::atoi(argv[2]) : 0;
    int end = argc == 3 ? begin+1 : count;
    if (std::fread(plate.data(), sizeof(RGB), plate.size(), stdin) != plate.size()) return 1;
    measureScene();
    seedRain();
    for (int i = begin; i < end; ++i) {
        int tick = intro ? i-(count-1) : i;
        float phase = ((tick+192)%192) / fps;
        float lamp = light(tick/fps, phase);
        frame = plate;
        illuminate(phase, lamp);
        rainfall(phase, lamp);
        if (std::fwrite(frame.data(), sizeof(RGB), frame.size(), stdout) != frame.size()) return 1;
    }
    return 0;
}
