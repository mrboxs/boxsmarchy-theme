// Cinder Reign. Offline compositing in the same camera as the original painting.
// All coordinates are in the 1600 x 900 design grid, except texture samples.
#include "live-wallpaper.hpp"

namespace {
struct V {
    float x, y, z;
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(float s) const { return {x * s, y * s, z * s}; }
};
V color(RGB p) { return {float(p.r), float(p.g), float(p.b)}; }
RGB rgb(V v) { return {channel(v.x), channel(v.y), channel(v.z)}; }
template <class T> T mix(T a, T b, float f) { return a + (b - a) * f; }
float sat(float x) { return std::clamp(x, 0.f, 1.f); }
float bell(float x) { return std::exp(-x * x); }
float pulse(float t, float start, float rise, float decay) {
    return fade(start - rise, start, t) * fade(start + decay, start, t);
}
std::mt19937 rng(62026);
float randf(float a, float b) { return mix(a, b, rng() / 4294967296.f); }
Image original;
V texture(float x, float y) {
    x = std::clamp(x * scale, 0.f, width - 1.01f);
    y = std::clamp(y * scale, 0.f, height - 1.01f);
    int i = int(y) * width + int(x);
    float f = x - int(x);
    return mix(mix(color(original[i]), color(original[i + 1]), f),
               mix(color(original[i + width]), color(original[i + width + 1]), f), y - int(y));
}

// Periodic turbulence. Scrolling one tile in eight seconds matches both
// value and velocity at playback wrap, including at the finest octave.
constexpr int tile = 512;
float noise[tile][tile];
void turbulence() {
    float grid[128][128];
    for (int n = 4; n <= 128; n *= 2) {
        for (auto& row : grid)
            for (float& v : row) v = randf(-1, 1);
        float amp = std::pow(4.f / n, .78f);
        for (int j = 0; j < tile; ++j)
            for (int i = 0; i < tile; ++i) {
                float x = float(i * n) / tile, y = float(j * n) / tile;
                int u = int(x), v = int(y);
                auto line = [&](int k) { return mix(grid[k][u], grid[k][(u + 1) % n], fade(0, 1, x - u)); };
                noise[j][i] += amp * mix(line(v), line((v + 1) % n), fade(0, 1, y - v));
            }
    }
}
float flow(float x, float y) {
    constexpr int mask = tile - 1;
    int i = int(std::floor(x)), j = int(std::floor(y));
    auto row = [&](int k) { return mix(noise[k & mask][i & mask], noise[k & mask][(i + 1) & mask], x - i); };
    return mix(row(j), row(j + 1), y - j);
}

struct Weather {
    float phase, a, wind, flash, distant, ambient, charge, breath, open, blink;
    float ignition, intensity;
    float jet(float distance) const {
        // The far end keeps burning after the dragon shuts off the jet.
        float travel = std::max(0.f, distance) / 875;
        return intensity * pulse(ignition - travel, 0, .46f, .77f);
    }
    explicit Weather(float t, float seconds) {
        phase = seconds / period;
        a = tau * phase;
        bool intro = t < 0;
        float wake = fade(-5.1f, -3.67f, t);
        float roar = intro ? pulse(t, -2.16f, 1.02f, 1.36f) : pulse(seconds, 4.46f, 1.17f, 1.52f);
        flash = intro ? pulse(t, -4.12f, .12f, .61f) : .74f * pulse(seconds, 1.93f, .13f, .53f);
        distant = intro ? .66f * pulse(t, -1.12f, .19f, .58f) : .55f * pulse(seconds, 6.64f, .2f, .66f);
        wind = 1 + .13f * std::sin(2 * a) + .09f * std::sin(3 * a) + .21f * flash + .24f * roar;
        ambient = .53f + .47f * wake + .038f * std::sin(2 * a);
        ignition = intro ? t + 2.33f : seconds - 4.35f;
        intensity = intro ? 1 : .64f;
        breath = jet(170);
        charge = wake * (.28f + .14f * std::sin(2 * a) + .09f * std::sin(3 * a)) + .78f * roar;
        open = wake * (.14f + .09f * std::sin(2 * a) + .05f * std::sin(4 * a)) + roar * (intro ? .87f : .56f);
        blink = intro ? 1 - fade(-4.94f, -4.47f, t) : pulse(seconds, 2.33f, .13f, .24f);
    }
};

struct Point {
    float x, y;
};
// Fractal midpoint displacement builds a main lightning channel and successive
// shorter leaders, each with a hot core, a narrow halo and broad cloud glow.
struct Bolt {
    std::vector<float> field = std::vector<float>(width * height);
    void fork(Point p, Point q, float energy, int depth) {
        float dx = q.x - p.x, dy = q.y - p.y, len = std::hypot(dx, dy);
        if (len > 2.6f) {
            float offset = randf(-.225f, .225f);
            Point m{p.x + .5f * dx + offset * dy, p.y + .5f * dy - offset * dx};
            fork(p, m, energy, depth);
            fork(m, q, energy, depth);
            if (depth && len > 24 && randf(0, 1) < .53f)
                fork(m, {m.x + len * randf(-.64f, .64f), m.y + len * randf(.15f, .54f)}, energy * .46f,
                     depth - 1);
            return;
        }
        float r = 12 * energy + 1;
        int l = std::max(0, int((p.x - r) * scale)), h = std::min(width - 1, int((p.x + r) * scale));
        int top = std::max(0, int((p.y - r) * scale)), end = std::min(height - 1, int((p.y + r) * scale));
        for (int j = top; j <= end; ++j)
            for (int i = l; i <= h; ++i) {
                float x = i / scale - p.x, y = j / scale - p.y;
                float u = sat((x * dx + y * dy) / (len * len + .0001f));
                float d = (sq(x - u * dx) + sq(y - u * dy)) / (energy * energy + .03f);
                float intensity =
                    energy
                    * (260 * std::exp(-1.7f * d) + 74 * std::exp(-.19f * d) + 23 * std::exp(-.018f * d));
                float& v = field[j * width + i];
                v = std::max(v, intensity);
            }
    }
    void path(std::initializer_list<Point> points) {
        Point p = *points.begin();
        for (Point q : points) {
            if (q.y > p.y) fork(p, q, 1, 2);
            p = q;
        }
    }
};
Bolt west, east;

void sky(const Weather& s) {
    constexpr int step = 5;
    struct Light {
        float shade, arc, hot;
    };
    Light row[2][width / step + 1];
    auto sample = [&](int j) {
        float y = j * step / scale;
        for (int i = 0; i <= width / step; ++i) {
            float x = i * step / scale;
            float n = flow(.73f * x + tile * s.phase, 1.17f * y);
            float cloud = flow(.45f * x + tile * s.phase + 34 * n, .69f * y + 34 * n);
            float sky = fade(740, 370, y);
            float arc = s.flash * (9 + 104 * bell((x - 278) / 166) * bell((y - 267) / 256))
                        + s.distant * (9 + 99 * bell((x - 644) / 117) * bell((y - 442) / 187));
            float storm = sky * (1 + .28f * cloud + .17f * n);
            float hot = bell((x - 680) / 311) * bell((y - 523) / 128);
            row[j % 2][i] = {s.ambient + (.15f * cloud + .055f * n) * sky, arc * storm, hot};
        }
    };
    sample(0);
    for (int j = 0; j < height; ++j) {
        int k = j / step;
        if (j % step == 0) sample(k + 1);
        float v = float(j % step) / step;
        auto at = [&](int i) {
            auto l = row[k % 2][i], r = row[1 - k % 2][i];
            return Light{mix(l.shade, r.shade, v), mix(l.arc, r.arc, v), mix(l.hot, r.hot, v)};
        };
        Light l = at(0);
        for (int i = 0; i < width; i += step) {
            Light r = at(i / step + 1);
            for (int m = 0; m < step; ++m) {
                int idx = j * width + i + m;
                float u = float(m) / step;
                RGB c = plate[idx];
                float fog = fade(15, 66, c.g);
                float arc = mix(l.arc, r.arc, u) * (.32f + .68f * fog);
                if (s.flash > 0) arc += west.field[idx] * s.flash;
                if (s.distant > 0) arc += east.field[idx] * s.distant;
                float rim = (s.flash + s.distant) * fade(74, 173, c.g) * 86;
                float heat = mix(l.hot, r.hot, u) * (s.breath * 37 + s.charge * 9);
                float shade = mix(s.ambient, mix(l.shade, r.shade, u), fog);
                frame[idx] =
                    rgb(color(c) * shade + V{.72f, .85f, 1.08f} * (arc + rim) + V{1, .42f, .12f} * heat);
            }
            l = r;
        }
    }
}

// Material coordinates for the trailing part of the cloak. The scan lines
// end before the saddle and the reins. Keep the frayed gaps in the weave.
namespace cape {
constexpr int w = 500, h = 462, top = 642;
float alpha[h][w];
void extract() {
    constexpr Point hem[] = {{0, 641},   {46, 634},  {68, 630},  {95, 648},  {120, 662}, {165, 687},
                             {185, 677}, {210, 658}, {241, 628}, {263, 619}, {287, 606}, {313, 575}};
    for (int i = 0; i < w; ++i) {
        float x = i / scale;
        int n = 1;
        while (x > hem[n].x) ++n;
        auto p = hem[n - 1], q = hem[n];
        float end = mix(p.y, q.y, (x - p.x) / (q.x - p.x));
        float start = 420 + .44f * x - 16 * bell((x - 94) / 28) - 24 * fade(260, 315, x);
        float skyTop = 24 + 25 * fade(0, 300, x);
        for (int j = 0; j < h; ++j) {
            float y = (j + top) / scale;
            int id = (j + top) * width + i;
            RGB c = original[id];
            float cloth = std::max(fade(1, 8, c.r - c.g), fade(28, 16, c.g));
            float bound = fade(start - 19, start - 4, y) * fade(end + 4, end - 2, y);
            alpha[j][i] = cloth * bound;
            float grain = flow(1.4f * x, 1.2f * y) * 9 + flow(11 * x, 8 * y) * 5;
            float v = mix(skyTop, 85.f, fade(405, 695, y)) + grain;
            float clear = bound * fade(312, 267, x);
            plate[id] = rgb(mix(color(c), V{v, v, v + 2}, clear));
        }
    }
}
struct Node {
    float x, y, light;
};
void draw(const Weather& s) {
    // Project a cloth mesh from the shoulder outwards. Depth and lift lag
    // behind the wind at the hem, with shorter ripples along the torn edges.
    constexpr int dx = 4, dy = 6;
    Node lines[2][w / dx + 1];
    auto line = [&](int j) {
        float y = (top + j * dy) / scale;
        float prevZ = 0, prevY = 0, x = w / scale;
        for (int i = w / dx; i >= 0; --i) {
            float u = 1 - float(i * dx) / w, v = (y - 548) / 110;
            float wave = 8 * u - 2 * s.a + 1.6f * v + .35f * std::sin(s.a);
            float ripple = 2 * wave - 1.5f * v - s.a;
            float amplitude = fade(.035f, .7f, u) * (.28f + .72f * u) * s.wind;
            float lift = amplitude
                         * (18 * std::sin(wave) + 4.5f * std::sin(ripple) + 8 * std::cos(s.a) - 6 * s.breath);
            float z = amplitude * (15 * std::cos(wave) + 5 * std::sin(ripple + .55f));
            if (i != w / dx) {
                float ds = dx / scale;
                x -= std::sqrt(std::max(.47f * ds * ds, ds * ds - sq(lift - prevY) - sq(z - prevZ)));
            }
            float depth = 1450 / (1450 - z);
            float angle = (z - prevZ) / (dx / scale);
            float light = s.ambient * (1 + .47f * angle + .12f * amplitude * std::sin(3 * wave))
                          + (.56f * s.flash + .26f * s.distant) * (1 + angle);
            lines[j % 2][i] = {300 + (x - 300) * depth, 548 + (y + lift - 548) * depth, light};
            prevY = lift;
            prevZ = z;
        }
    };
    // Extra cloth crosses the left edge of the composition during gusts.
    // Constrain the outer edge outside the camera frustum.
    for (int j = 0; j <= h / dy; ++j) {
        line(j);
        for (int i = 31; i >= 0; --i) lines[j % 2][i].x -= (lines[j % 2][0].x + 1) * sq(1 - i / 32.f);
        if (!j) continue;
        auto* high = lines[1 - j % 2];
        auto* low = lines[j % 2];
        for (int i = 0; i < w / dx; ++i) {
            Node p = high[i], q = high[i + 1], r = low[i], b = low[i + 1];
            auto tri = [&](Node a, Node b, Node c, bool reverse) {
                float det = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
                if (det < .001f) return;
                int left = std::max(0, int(std::min({a.x, b.x, c.x}) * scale));
                int right = int(std::max({a.x, b.x, c.x}) * scale);
                int first = int(std::min({a.y, b.y, c.y}) * scale);
                int last = int(std::max({a.y, b.y, c.y}) * scale);
                for (int row = first; row <= last; ++row)
                    for (int col = left; col <= right; ++col) {
                        float x = col / scale - a.x, y = row / scale - a.y;
                        float u = (x * (c.y - a.y) - y * (c.x - a.x)) / det;
                        float v = ((b.x - a.x) * y - (b.y - a.y) * x) / det;
                        if (u < -.0001f || v < -.0001f || u + v > 1.0001f) continue;
                        float light = a.light + u * (b.light - a.light) + v * (c.light - a.light);
                        if (reverse) {
                            u = 1 - u;
                            v = 1 - v;
                        }
                        float tx = std::clamp((i + u) * dx, 0.f, w - 1.01f);
                        float ty = std::clamp((j - 1 + v) * dy, 0.f, h - 1.01f);
                        int m = int(tx), n = int(ty);
                        auto f = [&](int k) { return mix(alpha[k][m], alpha[k][m + 1], tx - m); };
                        float opacity = mix(f(n), f(n + 1), ty - n);
                        if (opacity <= 0) continue;
                        RGB& target = frame[row * width + col];
                        V dye = texture(tx / scale, (ty + top) / scale) * light;
                        dye = dye + V{27, 4, 2} * (s.breath * fade(0, 280, tx / scale) * fade(12, 57, dye.x));
                        target = rgb(mix(color(target), dye, opacity));
                    }
            };
            tri(p, q, r, false);
            tri(b, r, q, true);
        }
    }
}
} // namespace cape

// Hinged mandible. Cut the lower teeth and the barbs from the original
// silhouette in camera space so a rigid rotation retains their proportions.
namespace dragon {
constexpr Point chin[] = {{810, 511}, {813, 504}, {816, 507}, {820, 507}, {813, 492}, {820, 499}, {825, 502},
                          {824, 486}, {832, 492}, {837, 481}, {843, 483}, {858, 470}, {878, 457}, {892, 451},
                          {922, 434}, {940, 416}, {958, 414}, {969, 457}, {960, 469}, {989, 478}, {954, 474},
                          {935, 482}, {950, 486}, {910, 493}, {892, 502}, {885, 508}, {877, 506}, {870, 511},
                          {868, 524}, {861, 521}, {854, 524}, {849, 536}, {841, 531}, {832, 546}, {825, 532},
                          {825, 522}, {812, 517}};
constexpr int x0 = 1270, x1 = 1590, y0 = 640, y1 = 890;
float mask[y1 - y0][x1 - x0];
float alpha(float x, float y) {
    x = x * scale - x0;
    y = y * scale - y0;
    if (x < 0 || y < 0 || x >= x1 - x0 - 1 || y >= y1 - y0 - 1) return 0;
    int u = int(x), v = int(y);
    auto row = [&](int k) { return mix(mask[k][u], mask[k][u + 1], x - u); };
    return mix(row(v), row(v + 1), y - v);
}
void setup() {
    for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i) {
            float x = i / scale, y = j / scale;
            int coverage = 0;
            for (float dv : {-.21f, .21f})
                for (float du : {-.21f, .21f}) {
                    bool inside = false;
                    Point p = chin[std::size(chin) - 1];
                    for (auto q : chin) {
                        if ((p.y > y + dv) != (q.y > y + dv)
                            && x + du < mix(p.x, q.x, (y + dv - p.y) / (q.y - p.y)))
                            inside = !inside;
                        p = q;
                    }
                    coverage += inside;
                }
            mask[j - y0][i - x0] = coverage * .25f;
        }
    // Expose a dark mouth cavity and the distant rain beneath the jaw.
    for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i) {
            float x = i / scale, y = j / scale;
            float clear =
                std::max({alpha(x, y), alpha(x - 1, y), alpha(x + 1, y), alpha(x, y - 1), alpha(x, y + 1)});
            // Clear the fine shadow below the chin as well as the cutout itself.
            float underside = fade(805, 811, x) * fade(913, 881, x) * fade(514, 523, y + .53f * (x - 816))
                              * fade(552, 541, y + .52f * (x - 817));
            clear = std::max(clear, underside);
            float cavity = fade(801, 862, x) * fade(538, 505, y + .44f * (x - 814));
            V cloud = texture(x - 55, y + 54) * .88f;
            RGB& p = plate[j * width + i];
            float inner = fade(515, 487, y + .55f * (x - 834));
            V throat = V{46, 20, 16} + V{137, 64, 26} * (inner * (1 + .27f * flow(x * 13, y * 11)));
            p = rgb(mix(color(p), mix(cloud, throat, cavity), clear * fade(959, 919, x)));
        }
    // Suppress the painted smoke. Its source becomes the hot exhalation.
    for (int j = 565; j < 852; ++j)
        for (int i = 790; i < 1296; ++i) {
            float x = i / scale, y = j / scale;
            float t = fade(535, 798, x), path = 399 + 100 * t;
            float smoke = fade(64, 20, std::abs(y - path)) * fade(495, 547, x) * fade(806, 745, x)
                          * fade(531, 499, y) * fade(354, 380, y);
            RGB& p = plate[j * width + i];
            float v = 34 + 30 * t + flow(x, y) * 10 + flow(8 * x, 6 * y) * 3;
            p = rgb(mix(color(p), V{v, v, v + 1}, smoke * .9f));
        }
}

void eye(const Weather& s) {
    float pupil = .77f + 1.1f * (1 - s.charge) + .23f * std::sin(2 * s.a);
    for (int j = 532; j < 673; ++j)
        for (int i = 1395; i < 1548; ++i) {
            float x = i / scale - 918.2f, y = j / scale - 375.9f;
            float u = x * .9f - y * .435f, v = x * .435f + y * .9f;
            float glow = bell(u / 20) * bell(v / 13);
            RGB& p = frame[j * width + i];
            V c = color(p) + V{131, 57, 6} * (glow * s.charge * (1 - s.blink));
            float d = sq(u / 10.6f) + sq(v / 5.85f);
            float lid = fade(.72f, 1.12f, d);
            if (lid < 1) {
                float stop = fade(.85f, -.65f, (1 - s.blink) * 6.6f - std::abs(v));
                float slit =
                    bell((x + .34f * y + 1.2f - .8f * std::cos(s.a)) / pupil) * fade(5, 2, std::abs(v));
                c = c * (1 - .96f * slit) + V{14, 4, 1} * slit;
                V scaleTint = texture(x + 919, y + 363) * .6f;
                c = mix(c, scaleTint, (1 - lid) * stop);
            }
            p = rgb(c);
        }
}
void jaw(const Weather& s) {
    float angle = .224f * s.open;
    float cs = std::cos(angle), sn = std::sin(angle);
    for (int j = 650; j < 947; ++j)
        for (int i = 1190; i < 1640; ++i) {
            float x = i / scale, y = j / scale;
            RGB& p = frame[j * width + i];
            V c = color(p);
            float gap = y - 463 + .48f * (x - 860);
            float furnace = bell((x - 873) / 60) * bell((gap - 10 * s.open) / 20);
            float heat = (.85f + .17f * flow(x * 6 + tile * s.phase * 6, y * 6)) * s.charge;
            c = c + V{160, 85, 19} * (heat * furnace);
            // Inverse of the hinge rotation about the jaw joint under the ear.
            float dx = x - 950, dy = y - 422;
            float u = 950 + dx * cs - dy * sn, v = 422 + dx * sn + dy * cs;
            float opacity = alpha(u, v) * fade(971, 928, u);
            if (opacity > 0) {
                V bone = texture(u, v);
                float rim = fade(532, 483, v + .46f * (u - 814));
                bone = bone * (s.ambient + .38f * s.flash) + V{147, 61, 14} * (rim * heat);
                c = mix(c, bone, opacity);
            }
            p = rgb(c);
        }
    eye(s);
}

// Turbulent plume along the dragon's line of sight. Two advecting layers
// entrain cold air at the boundary. The jet expands as it loses heat.
void exhale(const Weather& s) {
    float a = s.a, phase = s.phase;
    float reach = 26 + 316 * s.intensity;
    for (int j = 415; j < 1110; ++j)
        for (int i = 684; i < 1480; ++i) {
            float x = i / scale, y = j / scale;
            float d = 871 - x;
            float rise = std::max(0.f, d - 60);
            float tube = 462 + 13 * s.open + .44f * d - .00132f * rise * rise;
            float lift = .00097f * rise * rise + std::sin(.032f * d - 2 * a) * .072f * rise;
            float trail = tube - lift - 10 * std::sin(.056f * d - 3 * a) * fade(2, 148, d);
            if (std::abs(y - tube) > 141 && std::abs(y - trail) > 107) continue;
            float edge = fade(-45, 23, d) * fade(428, 385, d);
            float n = flow(x * 2.5f + phase * tile * 5, y * 3.25f + 24 * std::sin(a));
            float curls = flow(x * 5.4f + phase * tile * 10 + 29 * n, y * 7 + 41 * n);
            float w = 5 + fade(4, 353, d) * 41;
            float dist = (y - trail) / w + .84f * n + .36f * curls;
            float vapor = bell(dist) * sat(.63f + .35f * curls + .29f * n) * fade(398, 165, d) * edge
                          * fade(107, 74, std::abs(y - trail)) * fade(260, 324, y);
            RGB& p = frame[j * width + i];
            float coal = fade(300, 32, d);
            V c = mix(color(p), V{105, 106, 110} + V{111, 37, -10} * (coal * (.55f + s.charge)), vapor);
            float local = s.jet(d);
            if (local == 0) {
                p = rgb(c);
                continue;
            }
            float falloff = fade(reach + 35, reach - 56, d);
            float core = (y - tube) / (5 + (.056f + .105f * local) * std::max(0.f, d));
            float fine = flow(4 * x + phase * tile * 14 + 31 * curls, 6 * y + 34 * n);
            float jets = core + .35f * n + .29f * curls + .18f * fine;
            float depth = sat(1.16f - .85f * std::abs(jets) + .24f * fine + .18f * n);
            float clip = fade(141, 92, std::abs(y - tube)) * fade(689, 643, y);
            float flame = depth * fade(reach + 23, reach - 65, d - 49 * n - 26 * curls) * edge * clip;
            float strength = 1.71f * local;
            float hot = flame * strength;
            float haze = bell((y - tube) / (24 + .18f * std::max(0.f, d))) * clip;
            c = c + V{110, 39, 6} * (falloff * haze * strength * edge * (.66f + .19f * n));
            // Emissive edges blend into the smoke without a dark contour.
            c = c + V{236, 67, 4} * sat(hot * 2.1f) + V{32, 101, 25} * sat(hot - .17f)
                + V{0, 36, 143} * sat(hot - .86f);
            p = rgb(c);
        }
}
} // namespace dragon

// The flames behind the parapets illuminate moving banks of soot. Sample
// the upward flow at several scales so nearby roofs flicker independently.
struct Fire {
    float x, y, r;
};
constexpr Fire fires[] = {{754, 683, 34},  {789, 783, 17},  {919, 720, 25},  {980, 816, 22},
                          {1062, 864, 38}, {1495, 772, 22}, {1277, 480, 17}, {1421, 61, 26}};
void city(const Weather& s) {
    for (auto fire : fires) {
        auto [x, y, r] = fire;
        float flicker = .85f + .3f * flow(x, tile * 4 * s.phase) + .24f * flow(x, tile * 7 * s.phase);
        int first = std::max(0, int(scale * (y - 4 * r)));
        int last = std::min(height, int(scale * (y + .77f * r)));
        for (int j = first; j < last; ++j)
            for (int i = int(scale * (x - 3 * r)); i < scale * (x + 2 * r); ++i) {
                float u = (i / scale - x) / r, v = (y - j / scale) / r;
                float n = flow(87 * u + tile * s.phase, 76 * v - tile * 3 * s.phase);
                float k = flow(284 * u + 78 * n + tile * 3 * s.phase, 150 * v - tile * 7 * s.phase);
                float air = u + .35f * v + .56f * n;
                float smoke =
                    bell(air) * fade(0, 1.2f, v) * fade(4, 1.57f, v) * sat(.48f + .43f * n + .18f * k);
                RGB& p = frame[j * width + i];
                V c = mix(color(p), V{49, 46, 45}, smoke * .75f);
                float glow = bell(u + .27f * v) * bell((v - .19f) * .87f) * fade(-.77f, 0, v);
                float burn =
                    fade(-.04f, .08f, v) * sat(1.16f - v - .66f * std::abs(air) + .49f * k + .56f * n);
                c = c + V{67, 26, 4} * (glow * flicker) + V{163, 75, 18} * (glow * burn * flicker);
                p = rgb(c);
            }
    }
}

// Subpixel strokes, in design coordinates, for droplets and hot fragments.
void stroke(float x, float y, float dx, float dy, float radius, V light) {
    if (x < -50 || x > 1650 || y < -60 || y > 960) return;
    x *= scale;
    y *= scale;
    dx *= scale;
    dy *= scale;
    radius *= scale;
    bool horizontal = std::abs(dx) > std::abs(dy);
    if (horizontal) {
        std::swap(x, y);
        std::swap(dx, dy);
    }
    int count = std::max(1, int(std::abs(dy) + .5f));
    for (int i = 0; i < count; ++i) {
        float u = (i + .5f) / count;
        int row = int(std::floor(y + u * dy + .5f));
        if (row < 0 || row >= (horizontal ? width : height)) continue;
        float center = x + u * dx;
        float amount = 1 - u * u;
        for (int j = int(center - radius); j <= center + radius; ++j) {
            if (j < 0 || j >= (horizontal ? height : width)) continue;
            float f = 1 - std::abs(center - j) / radius;
            if (f <= 0) continue;
            RGB& p = frame[horizontal ? j * width + row : row * width + j];
            p = rgb(color(p) + light * (amount * f));
        }
    }
}

struct Ember {
    float age, speed, drift, u, size;
};
std::vector<Ember> sparks;
void embers(const Weather& s) {
    for (size_t k = 0; k < sparks.size(); ++k) {
        auto [age, speed, drift, u, size] = sparks[k];
        float t = age + s.phase * (k % 5 == 0 ? 7 : 3);
        t -= std::floor(t);
        float glow = fade(0, .09f, t) * fade(1, .57f, t) * size;
        float swirl = std::sin(10 * t + 7 * u + s.a);
        float x, y, dx, dy;
        if (k % 5 == 0) {
            float d = t * (180 + speed);
            x = 843 - d;
            y = 473 + 14 * s.open + .48f * d - .0018f * d * d + u * .24f * d + swirl * 6;
            dx = 9 * size;
            dy = -dx * (.48f - .0036f * d + u * .24f);
            glow *= .06f * s.charge + s.breath;
        } else if (k % 11 == 0) {
            // Long, wind-driven trails between the camera and the wall.
            x = 1570 + u * 138 - (140 + speed) * t;
            y = 708 + u * 17 + (drift - 80) - 108 * t + swirl * 5;
            dx = size * (12 + drift * .055f);
            dy = -dx * .62f;
            glow *= .76f;
        } else {
            auto [cx, cy, r] = fires[k % std::size(fires)];
            x = cx + u * r - t * drift * s.wind + swirl * 6;
            y = cy - t * speed;
            dx = drift * .021f * size;
            dy = speed * .021f * size;
            glow *= .7f;
        }
        V light = V{247, 104, 27} * glow;
        stroke(x, y, dx, dy, .55f + .45f * size, light);
        if (size > .84f) stroke(x, y, dx, dy, 2.5f, light * .21f);
    }
}

// Backtrack each drop from its landing point. Every new drop starts above
// the frame, so no streak appears halfway across the screen at the wrap.
struct Drop {
    float x, y, depth, speed, slant, impact, brightness;
};
std::vector<Drop> rain;
void rainstorm(const Weather& s) {
    float flash = s.flash + s.distant;
    for (auto d : rain) {
        float age = period * s.phase - d.impact;
        if (age > .25f) age -= period;
        if (age < .25f - period) age += period;
        float slope = d.slant + .084f * (s.wind - 1);
        if (age > 0) {
            if (d.y > 900 || age > .19f) continue;
            // Ballistic spray followed by a spreading ripple on the road.
            float t = age / .19f, r = t * (4 + 4 * d.depth);
            float y = d.y - 22 * t * (1 - t) * d.depth;
            V shine = V{92, 98, 107} * (d.brightness * (1 - t) * (1 + flash));
            stroke(d.x - r, y, -1, 1, 1, shine);
            stroke(d.x + .58f * r, y + .7f, 1, 1, .88f, shine);
            stroke(d.x - r, d.y, r * 2, 0, .88f, shine * .63f);
            continue;
        }
        float y = d.y + d.speed * age;
        if (y < 0 || y > 956) continue;
        float x = d.x - slope * d.speed * age;
        if (x < -36 || x > 1600) continue;
        float len = d.speed * (.018f + .011f * d.depth);
        float amount = d.brightness * (.56f + .44f * d.depth) * (s.ambient + .99f * flash);
        float warm = s.breath * bell((y - 548) / 119) * bell((x - 604) / 221);
        V light = V{40, 44, 50} + V{72, 20, -6} * warm;
        stroke(x, y, slope * len, -len, .62f + .45f * d.depth, light * amount);
    }

    // Firelight skips across the existing highlights in the shallow puddle.
    for (int j = 1190; j < height; ++j)
        for (int i = 177; i < 800; ++i) {
            float x = i / scale, y = j / scale;
            RGB& p = frame[j * width + i];
            float water = fade(15, 72, p.g) * bell((x - 363 + .52f * (y - 789)) / 80) * fade(744, 765, y)
                          * fade(500, 439, x);
            float ripple = flow(x * 4, y * 21 - tile * s.phase * 3);
            p = rgb(color(p) + V{121, 57, 13} * (water * (.13f + s.breath) * (.72f + .68f * ripple)));
        }
}

// Each piece of masonry leaves the broken corner with its own spin and
// horizontal momentum, then disappears into the smoke below the wall.
namespace rubble {
struct Block {
    float x, y, size, delay, speed, lift, spin;
};
constexpr Block blocks[] = {{1139, 575, 15, .11f, 65, 74, 1.78f},
                            {1159, 618, 13, .32f, 37, 63, -2.47f},
                            {1102, 620, 7, 0, 91, 42, 4.14f}};
void extract() {
    for (auto b : blocks) {
        for (int j = int(scale * (b.y - 23)); j < scale * (b.y + 23); ++j)
            for (int i = int(scale * (b.x - 23)); i < scale * (b.x + 23); ++i) {
                float x = i / scale, y = j / scale;
                float clear = fade(b.size + 7, b.size, std::hypot(x - b.x, y - b.y));
                RGB& p = plate[j * width + i];
                p = rgb(mix(color(p), texture(x - 35, y - 15), clear));
            }
    }
    // Replace the long, painted spark trails near the foreground rampart.
    for (int j = 1010; j < height; ++j)
        for (int i = 1980; i < width; ++i) {
            float x = i / scale, y = j / scale;
            if (x > 1443 && x < 1527 && y > 680 && y < 788) continue;
            RGB& p = plate[j * width + i];
            float f = fade(8, 32, p.r - p.g);
            if (f > 0) p = rgb(mix(color(p), texture(x, y + (j < height - 7 ? 3 : -3)), f));
        }
}
void draw(const Weather& s) {
    for (auto b : blocks) {
        float t = std::fmod(period * s.phase + 4 - 1.86f - b.delay, 4.f);
        if (t > 1.83f) continue;
        float x = 1193 - b.speed * t, y = 565 - b.lift * t + 93 * t * t;
        float opacity = fade(0, .19f, t) * fade(714, 630, y);
        float angle = b.spin * (t - 1.07f), sn = std::sin(angle), cs = std::cos(angle);
        for (int j = int((y - 19) * scale); j < (y + 19) * scale; ++j)
            for (int i = int((x - 19) * scale); i < (x + 19) * scale; ++i) {
                float u = (i / scale - x) * cs + (j / scale - y) * sn;
                float v = (j / scale - y) * cs - (i / scale - x) * sn;
                float cut = fade(1.06f, .84f, std::hypot(u * .98f, v * .91f) / b.size);
                if (cut <= 0) continue;
                V rock = texture(b.x + u, b.y + v);
                float matte = fade(79, 45, rock.y) + fade(91, 139, rock.y);
                RGB& p = frame[j * width + i];
                float light = s.ambient + .38f * s.flash + .18f * s.distant + .15f * sn;
                p = rgb(mix(color(p), rock * light, opacity * cut * matte));
            }
    }
}
} // namespace rubble

void setup() {
    original = plate;
    turbulence();
    west.path({{217, -4},
               {236, 88},
               {172, 152},
               {198, 209},
               {158, 248},
               {236, 313},
               {249, 365},
               {322, 450},
               {302, 527}});
    east.path({{747, 280}, {651, 338}, {668, 395}, {614, 440}, {635, 492}, {599, 557}, {626, 613}});
    cape::extract();
    dragon::setup();
    rubble::extract();
    for (int i = 0; i < 496; ++i)
        sparks.push_back({randf(0, 1), randf(32, 185), randf(22, 137), randf(-1, 1), randf(.32f, 1.46f)});
    for (int i = 0; i < 17800; ++i) {
        float x = randf(-490, 1600), depth = sq(randf(.02f, 1));
        float ground = 1004;
        if (x > 150 && x < 394) ground = randf(779, 855 - .25f * (x - 261));
        if (x >= 394 && x < 645) ground = randf(724, 738 + .32f * (645 - x));
        rain.push_back({x, ground, depth, randf(437, 640) + 1183 * depth, randf(.28f, .38f), randf(0, period),
                        randf(.34f, 1.37f)});
    }
}
void draw(float t, float seconds) {
    Weather s(t, seconds);
    sky(s);
    city(s);
    rubble::draw(s);
    cape::draw(s);
    dragon::jaw(s);
    dragon::exhale(s);
    embers(s);
    rainstorm(s);
}
} // namespace

int main(int argc, char** argv) { return render(argc, argv, setup, draw); }
