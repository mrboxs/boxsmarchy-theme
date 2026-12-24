// Kingfall. The rider crosses the ridge, reins in and faces the fallen king.
#include "live-wallpaper.hpp"

namespace {
struct Point {
    float x, y;
    Point operator+(Point p) const { return {x + p.x, y + p.y}; }
    Point operator-(Point p) const { return {x - p.x, y - p.y}; }
    Point operator*(float k) const { return {x * k, y * k}; }
};
float dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
float length(Point p) { return std::sqrt(dot(p, p)); }
template <class T> T mix(T a, T b, float t) { return a + (b - a) * t; }
float sat(float x) { return std::clamp(x, 0.f, 1.f); }
float bell(float x) { return std::exp(-x * x); }
std::mt19937 rng(50125);
float random(float a, float b) { return mix(a, b, rng() / 4294967296.f); }
RGB gray(float v) {
    auto c = channel(v);
    return {c, c, c};
}

// The horse is measured from the top left of a 300 x 230 detail of the
// painting. Retain its etched tones and the negative spaces in the tack.
constexpr Point origin{1210, 550};
struct Joint {
    Point pivot, at;
    float cs, sn;
    Joint(Point p, Point q, float angle = 0) : pivot(p), at(q), cs(std::cos(angle)), sn(std::sin(angle)) {}
    Point operator()(Point p) const {
        Point d = p - pivot;
        return at + Point{d.x * cs - d.y * sn, d.y * cs + d.x * sn};
    }
    Point local(Point p) const {
        Point d = p - at;
        return pivot + Point{d.x * cs + d.y * sn, d.y * cs - d.x * sn};
    }
};

template <class F> void area(Point lo, Point hi, F paint) {
    int first = std::max(0, int(lo.y * scale)), last = std::min(height - 1, int(hi.y * scale + 1));
    int left = std::max(0, int(lo.x * scale)), right = std::min(width - 1, int(hi.x * scale + 1));
    for (int j = first; j <= last; ++j)
        for (int i = left; i <= right; ++i) paint(frame[j * width + i], Point{i / scale, j / scale});
}

struct Part {
    struct Texel {
        float mask, ink;
    };
    std::vector<Texel> texels;
    int w, h;
    Point lo, hi;
    void trace(std::initializer_list<Point> shape) {
        lo = hi = *shape.begin();
        for (auto p : shape) {
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
        }
        lo = lo - Point{2, 2};
        hi = hi + Point{2, 2};
        int x0 = int(lo.x * scale), y0 = int(lo.y * scale);
        lo = Point{float(x0), float(y0)} * (1 / scale);
        w = int(hi.x * scale) - x0 + 1;
        h = int(hi.y * scale) - y0 + 1;
        texels.resize(w * h);
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                float x = (x0 + i) / scale, y = (y0 + j) / scale;
                bool inside = false;
                Point a = *(shape.end() - 1);
                for (auto b : shape) {
                    if ((a.y > y) != (b.y > y) && x < mix(a.x, b.x, (y - a.y) / (b.y - a.y)))
                        inside = !inside;
                    a = b;
                }
                if (!inside) continue;
                float v = plate[(int(origin.y * scale) + y0 + j) * width + int(origin.x * scale) + x0 + i].g;
                float mask = fade(107, 53, v);
                texels[j * w + i] = {mask, mask * std::min(v, 57.f)};
            }
    }
    void sample(RGB& pixel, Point uv, float light) const {
        Point p = (uv - lo) * scale;
        if (p.x < 0 || p.y < 0 || p.x >= w - 1 || p.y >= h - 1) return;
        int i = int(p.x), j = int(p.y);
        auto row = [&](int k) {
            auto a = texels[k * w + i], b = texels[k * w + i + 1];
            return Texel{mix(a.mask, b.mask, p.x - i), mix(a.ink, b.ink, p.x - i)};
        };
        auto a = row(j), b = row(j + 1);
        float coverage = mix(a.mask, b.mask, p.y - j);
        if (coverage > 0) pixel = gray(pixel.g * (1 - coverage) + light * mix(a.ink, b.ink, p.y - j));
    }
    void draw(const Joint& joint, float light) const {
        Point center = joint((lo + hi) * .5f);
        Point radius = (hi - lo) * .5f;
        float padding = std::abs(joint.sn) * std::max(radius.x, radius.y) + 2;
        radius = radius + Point{padding, padding};
        area(center - radius, center + radius,
             [&](RGB& p, Point pos) { sample(p, joint.local(pos), light); });
    }
} barrel, neck, head, rider, helm, cloak;

float ground(float x) { return 770.5f - .084f * (x - origin.x) - .05f * std::max(0.f, x - 1445); }
void extract() {
    barrel.trace({{68, 126},  {83, 111},  {92, 98},   {103, 97},  {114, 100}, {124, 91},
                  {145, 92},  {163, 101}, {176, 99},  {194, 108}, {204, 113}, {209, 124},
                  {210, 140}, {206, 153}, {198, 157}, {180, 154}, {158, 154}, {150, 163},
                  {129, 165}, {112, 167}, {96, 161},  {83, 160},  {74, 158},  {68, 148}});
    neck.trace({{37, 85},
                {45, 78},
                {72, 79},
                {95, 91},
                {100, 96},
                {104, 100},
                {107, 124},
                {94, 145},
                {72, 148},
                {66, 143},
                {65, 130},
                {59, 120},
                {52, 113},
                {46, 113},
                {35, 99}});
    head.trace({{17, 77},
                {36, 76},
                {52, 84},
                {54, 103},
                {49, 117},
                {41, 121},
                {38, 128},
                {39, 135},
                {19, 137},
                {17, 108}});
    rider.trace({{96, 88},
                 {109, 76},
                 {114, 54},
                 {124, 43},
                 {135, 39},
                 {145, 45},
                 {149, 78},
                 {154, 97},
                 {151, 116},
                 {127, 127},
                 {101, 112},
                 {96, 101}});
    helm.trace({{113, 21}, {137, 20}, {138, 40}, {132, 44}, {120, 50}, {114, 49}});
    cloak.trace({{130, 49},
                 {134, 39},
                 {161, 44},
                 {216, 53},
                 {290, 57},
                 {288, 100},
                 {268, 122},
                 {225, 115},
                 {202, 115},
                 {182, 102},
                 {161, 99},
                 {146, 85}});

    // Reconstruct mist behind the traveling silhouette. Restrict the lower
    // edge to the snow line, leaving the shrubs and their shadows intact.
    frame = plate;
    for (int j = 902; j < 1236; ++j)
        for (int i = 1950; i < 2400; ++i) {
            float u = i / scale - origin.x, v = j / scale - origin.y;
            float low = ground(i / scale) - origin.y;
            float mask = fade(94, 113, u) * fade(178, 150, u) * fade(14, 24, v) * fade(119, 97, v);
            auto box = [&](float x, float y, float w, float h, float pad) {
                float d = std::max(std::abs(x - u) - w, std::abs(y - v) - h);
                mask = std::max(mask, fade(pad, 0, d));
            };
            box(202, 86, 78, 31, 10);
            box(118, 111, 97, 32, 10);
            box(145, 143, 83, 25, 12);
            box(234, 160, 25, 32, 9);
            for (float x : {54, 113, 175, 217}) box(x, 189, 9, 29, 6);
            box(130, 170, 77, 10, 9);
            box(182, 184, 11, 9, 7);
            float alpha = mask * fade(low + 2.5f, low, v);
            if (alpha <= 0) continue;
            int idx = j * width + i;
            int source = (880 + (j + 57) % 132) * width + 1815 + (i + 19) % 123;
            float grain =
                std::clamp(frame[source].g - .5f * (frame[source + 5].g + frame[source - 5].g), -8.f, 8.f);
            float fog = 104 + .169f * v + 16 * bell((u - 132) / 94) - 4 * bell((v - 83) / 29);
            float cloud = 4 * std::sin(.026f * u + .05f * v) + 2 * std::cos(.16f * u - .09f * v);
            float g = mix(fog + cloud, 88.f, fade(low - 3, low + 1, v)) + .6f * grain + random(-2.6f, 2.6f);
            plate[idx] = gray(mix(float(frame[idx].g), g, alpha));
        }
}

// Antialiased tapered strokes with a narrow silver rim along the lit side.
void stroke(Point a, Point b, float r0, float r1, float ink, float rim = 0) {
    Point axis = b - a;
    float len = std::max(.001f, length(axis));
    float pad = std::max(r0, r1) + 1;
    area({std::min(a.x, b.x) - pad, std::min(a.y, b.y) - pad},
         {std::max(a.x, b.x) + pad, std::max(a.y, b.y) + pad}, [&](RGB& p, Point pos) {
             Point d = pos - a;
             float f = sat(dot(d, axis) / (len * len)), r = mix(r0, r1, f);
             float edge = sat(.53f + (r - length(d - axis * f)) * scale);
             if (edge <= 0) return;
             float side = (d.y * axis.x - d.x * axis.y) / (len * std::max(.1f, r));
             p = gray(mix(float(p.g), ink + rim * bell((side - .52f) / .35f), edge));
         });
}

// Distance is expressed in strides remaining to the halt. The final stride
// shortens, and speed drops continuously to zero before the loop begins.
float distance(float stride) {
    return stride < .8f ? stride * (105 + 20 * stride) : 96.8f + 137 * (stride - .8f);
}
struct Motion {
    static constexpr float halt = .64f, strideTime = 1.47f;
    float seconds, a, gust, cycle, walking, beat, light;
    Point pos;
    Motion(float t, float phase) : seconds(phase), a(phase * tau / period) {
        float remaining = std::max(0.f, -t - halt);
        cycle = (remaining < .75f ? sq(remaining) / 1.5f : remaining - .375f) / strideTime;
        walking = fade(0, .78f, remaining);
        beat = -tau * cycle;
        gust = .75f + .17f * std::sin(2 * a) + .2f * std::cos(3 * a - .56f);
        light = .65f + .35f * fade(-5.3f, -2.4f, t);
        float x = origin.x + distance(cycle) + .92f * std::sin(a - .4f) + .64f * std::sin(2 * a);
        float y = ground(x + 131) - ground(origin.x + 131) + origin.y;
        pos = {x, y + .68f * std::sin(2 * a + .2f) + walking * 1.54f * std::sin(2 * beat - .38f)};
    }
    static float landingTime(float cycle) {
        float q = strideTime * cycle;
        return -halt - (q < .375f ? std::sqrt(1.5f * q) : q + .375f);
    }
};

struct Leg {
    bool hind, near;
    float landing, rest, root;
    Point contact(int step) const {
        float x = origin.x + (step == 0 ? rest : distance(landing + step) + root - 41);
        return {x, ground(x) + (hind ? 2.1f : 1.2f)};
    }
    void draw(const Motion& s) const {
        int step = std::max(0, int(std::ceil(s.cycle - landing)));
        Point hoof = contact(step);
        float lift = 0, tilt = 0;
        if (step) {
            float phase = fade(.6f, 1.f, step + landing - s.cycle);
            lift = std::sin(tau * .5f * phase);
            hoof = mix(hoof, contact(step - 1), phase);
            hoof.y -= (hind ? 13 : 18) * lift;
            tilt = lift * (1 - phase) * 9;
        } else if (near && !hind) {
            float paw = fade(3.11f, 3.65f, s.seconds) * fade(4.12f, 3.65f, s.seconds);
            hoof = hoof + Point{-7 * std::sin((s.seconds - 3.52f) * 5) * paw, -9 * paw};
            lift = .54f * paw;
        }
        float ink = (near ? 29 : 22) * s.light, rim = (near ? 15 : 9) * s.light;
        Point contactPoint = {hoof.x, ground(hoof.x) + 2};
        area(contactPoint - Point{19, 4}, contactPoint + Point{19, 4}, [&](RGB& p, Point pos) {
            Point d = pos - contactPoint;
            float shadow = bell(d.x / 10) * bell((d.y + .09f * d.x) / 1.6f) * (.63f - .53f * lift);
            p = gray(p.g * (1 - shadow));
        });
        Point ankle = hoof + Point{3.7f - tilt, -8.3f};
        float reach = ankle.x - s.pos.x - root;
        Point socket = s.pos + Point{root, hind ? 133.f : 137.f};
        Point upper = socket + Point{.28f * reach + (hind ? -5 : 2), hind ? 21.f : 15.f};
        // The fore knee folds forward, the hock behind the stifle. During
        // support the cannon stays nearly straight under the loaded joint.
        Point axis = ankle - upper;
        float len = std::max(1.f, length(axis));
        Point normal = {-axis.y / len, axis.x / len};
        float bend = hind ? -9 - 8 * lift : 3.3f + 16 * lift;
        Point joint = upper + axis * (hind ? .48f : .54f) + normal * bend;
        stroke(socket, upper, hind ? 15 : 12, hind ? 10 : 8, ink, rim);
        stroke(upper, joint, hind ? 10 : 8, 4.2f, ink, rim);
        stroke(mix(upper, joint, .83f), joint, hind ? 4.6f : 3.7f, hind ? 5.1f : 4.25f, ink + 2, rim);
        stroke(joint, mix(joint, ankle, .46f), hind ? 5.1f : 4.25f, 2.65f, ink - 2, rim);
        stroke(mix(joint, ankle, .46f), ankle, 2.65f, 3.2f, ink, rim);
        stroke(mix(joint, ankle, .83f), ankle, 3, 4.1f, ink + 2, rim);
        stroke(ankle, hoof + Point{tilt, -2}, 3.6f, 3.2f, ink - 2, rim * .62f);
        stroke(hoof + Point{-3 + tilt, -1.1f}, hoof + Point{2 + tilt, -1.9f}, 2, 3.1f, ink - 5, 4);
    }
};
constexpr Leg legs[] = {{false, false, .52f, 114, 94},
                        {true, false, .71f, 218, 191},
                        {false, true, .01f, 51, 86},
                        {true, true, .26f, 168, 182}};

// Project the cloak from its clasp along a grid of inextensible strips.
// A gust reaches the torn ends later than the folds across the shoulder.
void mantle(const Motion& s, const Joint& shoulder) {
    struct Knot {
        Point p, uv;
        float light;
    };
    constexpr int columns = 56, rows = 30;
    Knot surface[2][columns + 1];
    auto triangle = [&](Knot a, Knot b, Knot c) {
        auto ab = b.p - a.p, ac = c.p - a.p;
        float det = ab.x * ac.y - ab.y * ac.x;
        if (std::abs(det) < .001f) return;
        Point lo{std::min({a.p.x, b.p.x, c.p.x}), std::min({a.p.y, b.p.y, c.p.y})};
        Point hi{std::max({a.p.x, b.p.x, c.p.x}), std::max({a.p.y, b.p.y, c.p.y})};
        area(lo, hi, [&](RGB& p, Point pos) {
            Point d = pos - a.p;
            float u = (d.x * ac.y - d.y * ac.x) / det, v = (ab.x * d.y - ab.y * d.x) / det;
            if (u < -.0001f || v < -.0001f || u + v > 1.0001f) return;
            float f = 1 - u - v;
            cloak.sample(p, a.uv * f + b.uv * u + c.uv * v, a.light * f + b.light * u + c.light * v);
        });
    };
    for (int j = 0; j <= rows; ++j) {
        float y = 36 + 3 * j, v = (y - 73) / 47;
        float prev = 0, prevZ = 0, x = 126;
        for (int i = 0; i <= columns; ++i) {
            float u = 3 * i / 151.f;
            float wave = 8 * u - 4 * s.a + .91f * v + .35f * std::sin(2 * s.a);
            float ripple = 2.36f * wave + 2.44f * s.a + 1.27f * v;
            float wind = fade(.11f, .87f, u) * (.42f + .58f * u) * (.92f * s.gust + .15f * s.walking);
            float lift = wind * (10 * std::sin(wave) + 3.1f * std::sin(ripple) - 5.3f)
                         + sq(u) * 6 * std::cos(2 * s.a - .8f + v);
            float z = wind * (9 * std::cos(wave) + 2.8f * std::cos(ripple + .61f));
            if (i) x += std::sqrt(std::max(2.5f, 9 - sq(lift - prev) - sq(z - prevZ)));
            float depth = 750 / (750 - z);
            Point projected = {132 + (x - 132) * depth, 55 + (y + lift - 55) * depth};
            float light = s.light * (1 + .18f * (z - prevZ) + .08f * wind * std::sin(wave * 3));
            surface[j % 2][i] = {shoulder(projected), {126.f + 3 * i, y}, light};
            prevZ = z;
            prev = lift;
        }
        if (!j) continue;
        auto* high = surface[1 - j % 2];
        auto* low = surface[j % 2];
        for (int i = 0; i < columns; ++i) {
            triangle(high[i], high[i + 1], low[i]);
            triangle(low[i + 1], low[i], high[i + 1]);
        }
    }
}

void tail(const Motion& s) {
    for (int i = 0; i < 76; ++i) {
        float side = std::sin(13.3f * i), size = .87f + .16f * std::sin(i * 4.78f);
        Point last = s.pos + Point{197, 117};
        for (int k = 1; k <= 21; ++k) {
            float u = k * size / 21;
            float swing = std::sin(s.a - 2.4f * u + .26f * side) + .45f * std::cos(3 * s.a - 5 * u);
            float fly = sq(u) * (9 * swing + 9 * s.gust + 8 * s.walking);
            float spread = fade(0, .22f, u) * (side * (5 + 3 * u) + 4 * u * std::sin(i + 2 * s.a - 9 * u));
            Point p = s.pos
                      + Point{197 + 50 * u + 4.5f * std::sin(6 * u) + fly + spread,
                              117 + 74 * u - .61f * fly - spread * .56f};
            float r = (.93f - .63f * u) * (.84f + .18f * std::sin(i));
            stroke(last, p, r, r - .03f, (24 + 6 * std::cos(i)) * s.light);
            last = p;
        }
    }
}
void rein(Point start, Point finish, float slack, float light) {
    Point last = start;
    for (int i = 1; i <= 28; ++i) {
        float u = i / 28.f;
        Point next = mix(start, finish, u) + Point{0, 4 * u * (1 - u) * slack};
        stroke(last, next, .47f, .47f, 19 * light, 5);
        last = next;
    }
}

struct Mount {
    Joint body, withers, poll, saddle, visor;
    explicit Mount(const Motion& s)
        : body({0, 0}, s.pos),
          withers({88, 122}, body({88, 122}),
                  .045f * std::sin(2 * s.a) + .105f * s.walking * std::sin(2 * s.beat + 1)
                      + .158f * bell((s.seconds - 3.92f) / .74f) - .07f * bell((s.seconds - 6.25f) / .64f)),
          poll({46, 98}, withers({46, 98}),
               .047f * std::sin(2 * s.a - .1f) + .15f * s.walking * std::sin(2 * s.beat + .7f)
                   + .21f * bell((s.seconds - 4.06f) / .7f) - .17f * bell((s.seconds - 6.11f) / .57f)),
          saddle({137, 105}, body({137, 105}),
                 .017f * std::sin(s.a) + .046f * s.walking * std::cos(2 * s.beat)),
          visor({125, 45}, saddle({125, 45}),
                .11f + .058f * std::sin(s.a) + .033f * std::cos(2 * s.a)
                    + s.walking * (.064f * std::cos(2 * s.beat + .57f) - .16f)) {}
    void draw(const Motion& s) const {
        tail(s);
        for (auto leg : legs) leg.draw(s);
        barrel.draw(body, s.light);
        neck.draw(withers, s.light);
        head.draw(poll, s.light);
        Point bit = poll({37, 126}), hand = saddle({102, 88});
        float slack = length(hand - bit);
        rein(bit, hand, 17 + (82 - slack) * .37f, s.light);
        rein(bit + Point{0, 2}, hand + Point{3, 2}, 25 + (82 - slack) * .42f, s.light);
        rider.draw(saddle, s.light);
        helm.draw(visor, s.light);
        mantle(s, saddle);
    }
};

// A periodic density field for streaks of valley mist and spindrift.
constexpr int tile = 512;
float field[tile][tile];
void atmosphere() {
    float knots[128][128];
    for (int count = 4; count <= 128; count *= 2) {
        for (auto& row : knots)
            for (float& v : row) v = random(-1, 1);
        float amp = std::pow(4.f / count, .68f);
        for (int j = 0; j < tile; ++j)
            for (int i = 0; i < tile; ++i) {
                float x = i * float(count) / tile, y = j * float(count) / tile;
                int u = int(x), v = int(y);
                auto row = [&](int k) {
                    return mix(knots[k][u], knots[k][(u + 1) % count], fade(0, 1, x - u));
                };
                field[j][i] += amp * mix(row(v), row((v + 1) % count), fade(0, 1, y - v));
            }
    }
    // Remove stationary snow streaks from the open sky. Keep the needles
    // and ridgelines outside this pass.
    frame = plate;
    for (int j = 2; j < 450; ++j)
        for (int i = 1130; i < width - 7; ++i) {
            float x = i / scale, y = j / scale;
            float skyline = x < 940 ? .58f * (x - 712) + 107 : x < 1365 ? 252 : 171;
            if (y > skyline) continue;
            int n = j * width + i;
            float g = frame[n].g;
            float lo = frame[n - 5].g, hi = frame[n + 5].g;
            float f = fade(9, 25, g - std::max(lo, hi));
            plate[n] = gray(mix(g, .5f * (lo + hi), f));
        }
}
float noise(float x, float y) {
    constexpr int mask = tile - 1;
    int i = int(std::floor(x)), j = int(std::floor(y));
    auto row = [&](int k) { return mix(field[k & mask][i & mask], field[k & mask][(i + 1) & mask], x - i); };
    return mix(row(j), row(j + 1), y - j);
}

void valley(const Motion& s, float time) {
    constexpr int step = 5;
    static_assert(width % step == 0);
    struct Air {
        float light, haze, low;
    };
    Air rows[2][width / step + 1];
    float phase = s.seconds / period;
    float opening = fade(-4.55f, -1.32f, time);
    float peak = fade(-3.05f, -1.27f, time) * fade(-.06f, -1.27f, time);
    float beam = 805 + 112 * std::sin(s.a + .8f) - 300 * (1 - opening);
    auto wind = [&](float x, float y, float distance) {
        return mix(noise(x - distance * phase, y), noise(x + distance * (1 - phase), y), fade(0, 1, phase));
    };
    auto sample = [&](int j) {
        float y = j * step / scale;
        for (int i = 0; i <= width / step; ++i) {
            float x = i * step / scale;
            float n = wind(.56f * x, 1.36f * y, 146);
            float cloud = wind(.94f * x + 25 * n, 1.95f * y + 32 * n, 265);
            float light = s.light + .054f * cloud + .061f * n;
            float face = bell((x - 495) / 362) * bell((y - 348) / 282);
            float breakLight = x + .94f * y - beam;
            float rays = bell(breakLight / 146) + .45f * bell((breakLight - 214) / 39)
                         + .41f * bell((breakLight + 175) / 51);
            light +=
                face * (opening * (.08f + .17f * rays + .09f * cloud) + .31f * peak - .42f * (1 - opening));
            float sky = fade(466, 225, y) * fade(566, 846, x);
            light += sky * (.19f * n + .093f * cloud - .14f * (1 - opening));
            float air = fade(774, 978, x);
            float haze = 0, low = 0;
            if (y > 225) {
                float veil = wind(.78f * x, 4.81f * y + 28 * n, 310);
                float trough = bell((y - 391 - .097f * (x - 1280) + 34 * cloud) / 91);
                float basin = bell((y - 607 + 39 * n) / 120);
                haze = air
                       * (trough * (21 * veil + 12 * n + 8)
                          + basin * (15 * cloud + 19 * veil + 13 * (1 - opening)))
                       * fade(225, 321, y);
                float floor = ground(x) - 15 + 13 * n;
                float swirl = noise(1.67f * x - tile * phase, 7 * y + 46 * veil);
                float powder = bell((y - floor) / 43) * fade(552, 925, x);
                low = powder * std::max(0.f, 13 + 13 * swirl + 8 * veil + 16 * (1 - opening));
            }
            rows[j % 2][i] = {light, haze, low};
        }
    };
    sample(0);
    for (int j = 0; j < height; ++j) {
        int k = j / step;
        if (j % step == 0) sample(k + 1);
        float v = float(j % step) / step;
        auto column = [&](int i) {
            auto p = rows[k % 2][i], q = rows[1 - k % 2][i];
            return Air{mix(p.light, q.light, v), mix(p.haze, q.haze, v), mix(p.low, q.low, v)};
        };
        Air l = column(0);
        for (int i = 0; i < width; i += step) {
            Air r = column(i / step + 1);
            for (int u = 0; u < step; ++u) {
                int idx = j * width + i + u;
                float f = float(u) / step, g = plate[idx].g;
                float fog = mix(l.haze, r.haze, f) * fade(29, 101, g) + mix(l.low, r.low, f) * fade(8, 65, g);
                float value = g * mix(l.light, r.light, f) + s.light * fog;
                frame[idx] = gray(value - .61f * std::max(0.f, value - 197));
            }
            l = r;
        }
    }
}

// Flakes tumble at different distances from a fixed camera. Exposure
// stretches fast flakes into soft streaks and defocuses the nearest ones.
struct Flake {
    float x, y, depth, wind, fall, start, life, spin, light;
};
std::vector<Flake> flakes;
void flake(Point at, Point velocity, float radius, float light) {
    float axis = length(velocity) + .001f;
    Point dir = velocity * (1 / axis);
    float w = radius + .21f * axis;
    Point bound = {2.1f * w, 2.1f * w};
    area(at - bound, at + bound, [&](RGB& p, Point pos) {
        Point d = pos - at;
        float r = sq(dot(d, dir) / w) + sq((d.y * dir.x - d.x * dir.y) / radius);
        if (r < 4) p = gray(p.g + light * std::exp(-r) * (1 - p.g / 264.f));
    });
}
void snowfall(const Motion& s, bool distant) {
    for (const auto& f : flakes) {
        if ((f.depth > 1.46f) != distant) continue;
        float age = s.seconds - f.start;
        if (age < 0) age += period;
        if (age >= f.life) continue;
        float z = f.depth, angle = f.spin * age + f.x;
        float roll = std::sin(angle);
        float eddy = .016f * f.y + .005f * f.x + 2 * s.a;
        float gust = 17 * std::sin(eddy) - 9 * std::cos(3 * s.a) + 4 * std::sin(5 * s.a);
        float x = f.x + (age * f.wind + gust + 9 * roll) / z;
        float y = f.y + (age * f.fall + 13 * std::sin(eddy - .7f) + 5 * std::cos(angle)) / z;
        if (x < -9 || x > 1609 || y < -9 || y > 909) continue;
        float density = fade(0, .58f, age) * fade(f.life, f.life - .89f, age);
        if (distant)
            density *= fade(19, 58,
                            plate[std::clamp(int(y * scale), 0, height - 1) * width
                                  + std::clamp(int(x * scale), 0, width - 1)]
                                .g);
        float blur = fade(.78f, .36f, z);
        float radius = .35f + .38f / z + 1.49f * blur;
        float speed = f.wind + 27 * std::cos(eddy) + 21 * std::sin(3 * s.a) + 9 * f.spin * std::cos(angle);
        float light =
            f.light * (.56f + .44f * sq(roll)) * density * (1 - .66f * blur) * (.55f + .45f * s.light);
        flake({x, y}, {.034f * speed / z, .034f * (f.fall - 6 * roll) / z}, radius, light);
    }
}

// Exhaled air cools and curls back in the crosswind. Reconstruct the
// position of the muzzle or visor at the start of each puff.
void vapor(Point source, float age, float size, float light) {
    float spread = (1 - std::exp(-age * 2.17f)) * size;
    Point center = source + Point{(-52 + 29 * age) * spread, (13 - 19 * age) * spread};
    float rx = (7 + 23 * age) * size, ry = (3 + 13 * age) * size;
    Point bound = {2.35f * rx, 2.35f * ry};
    float fadeOut = fade(0, .12f, age) * fade(1.36f, .24f, age);
    area(center - bound, center + bound, [&](RGB& p, Point pos) {
        Point d = pos - center;
        float n = noise(8 * d.x - 141 * age, 10 * d.y + 93 * age);
        float f = noise(17 * d.x + 39 * n - 216 * age, 23 * d.y + 130 * age + 48 * n);
        float density = bell(d.x / rx + .38f * f) * bell((d.y + .14f * d.x) / ry + .47f * n + .22f * f);
        float opacity = sat(.62f + .31f * n + .34f * f) * density * fadeOut;
        p = gray(mix(float(p.g), 221 * light, opacity * .32f));
    });
}
void breath(const Motion& s, float t) {
    auto puff = [&](float start, bool mask) {
        float age = s.seconds - start;
        if (age < 0) age += period;
        if (age >= 1.83f) return;
        for (int k = 0; k < 5; ++k) {
            float elapsed = age - .105f * k;
            if (elapsed <= 0 || elapsed > 1.36f) continue;
            float delay = elapsed * .78f;
            float when = t >= 0 ? 0 : t - delay;
            Mount m(Motion(when, std::fmod(s.seconds + period - delay, period)));
            Point pos = mask ? m.visor({117, 39}) : m.poll({22, 128});
            vapor(pos, elapsed, (mask ? .57f : 1.f) * (1 - .072f * k), s.light);
        }
    };
    for (float start : {.57f, 3.76f, 6.16f}) puff(start, false);
    for (float start : {1.85f, 5.12f}) puff(start, true);
}

struct Grain {
    float dx, delay, vx, vy, r;
};
std::vector<Grain> grains;
void hoofprint(Point p, float age, float light) {
    if (age < 0 || age > .72f) return;
    Point center = p + Point{age * 43, -5 - age * 6};
    Point extent{12 + 48 * age, 7 + 21 * age};
    area(center - extent, center + extent, [&](RGB& px, Point pos) {
        Point d = pos - center;
        float n = noise(d.x * 9, d.y * 14 - 130 * age);
        float dust = bell(2 * d.x / extent.x) * bell(2 * d.y / extent.y + .45f * n) * sat(.55f + .39f * n);
        px = gray(mix(float(px.g), 192 * light, dust * fade(0, .09f, age) * fade(.72f, .18f, age)));
    });
    for (auto g : grains) {
        float t = age - g.delay;
        if (t < 0) continue;
        float h = t * (g.vy - 176 * t);
        if (h < 0) continue;
        float l = 87 * light * fade(.68f, .16f, t) * fade(0, 2, h);
        flake(p + Point{g.dx + t * g.vx, -h}, {0, 1}, g.r, l);
    }
}
void powder(const Motion& s, float t) {
    for (auto leg : legs)
        for (int step = 0; step <= 3; ++step) {
            float age = t - Motion::landingTime(step + leg.landing);
            hoofprint(leg.contact(step), age, s.light);
        }
    if (t >= 0) hoofprint(legs[2].contact(0), s.seconds - 4.08f, .86f);

    // Fine snow skimmed off the crest passes in front of the hooves.
    float wind = tile * s.seconds / period;
    area({900, 708}, {1600, 820}, [&](RGB& p, Point pos) {
        float h = ground(pos.x) - pos.y;
        if (h < -13 || h > 37) return;
        float n = noise(.96f * pos.x - wind, 6 * h);
        float mist = noise(3 * pos.x - 2 * wind + 31 * n, 18 * h - 42 * n);
        float veil = sat(.21f + .55f * n + .41f * mist) * bell((h - 6 - 8 * n) / 10);
        p = gray(mix(float(p.g), 184 * s.light, veil * .28f * s.gust * fade(900, 1110, pos.x)));
    });
}

void setup() {
    extract();
    atmosphere();
    for (int i = 0; i < 3840; ++i) {
        float depth = .41f + 2.91f * std::sqrt(random(0, 1));
        flakes.push_back({random(-650, 1630), random(-586, 929), depth, random(58, 157), random(57, 121),
                          random(0, period), random(4.9f, 7.95f), random(1.3f, 4.3f), random(69, 214)});
    }
    for (int i = 0; i < 74; ++i)
        grains.push_back(
            {random(-7, 7), random(0, .084f), random(-35, 81), random(18, 112), random(.35f, .97f)});
}
void draw(float t, float seconds) {
    Motion s(t, seconds);
    valley(s, t);
    snowfall(s, true);
    breath(s, t);
    Mount horse(s);
    horse.draw(s);
    powder(s, t);
    snowfall(s, false);
}
} // namespace

int main(int argc, char** argv) { return render(argc, argv, setup, draw); }
