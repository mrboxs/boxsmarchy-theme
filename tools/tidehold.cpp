// Tidehold. The camera stays on the rocks overlooking the tidal inlet.
#include "live-wallpaper.hpp"

namespace {
struct Vec {
    float x, y, z;
    Vec operator+(Vec v) const { return {x + v.x, y + v.y, z + v.z}; }
    Vec operator-(Vec v) const { return {x - v.x, y - v.y, z - v.z}; }
    Vec operator*(float f) const { return {x * f, y * f, z * f}; }
};
struct Point {
    float x, y;
};
Vec color(RGB p) { return {float(p.r), float(p.g), float(p.b)}; }
RGB rgb(Vec c) { return {channel(c.x), channel(c.y), channel(c.z)}; }
template <typename T> T mix(T a, T b, float f) { return a + (b - a) * f; }
float bell(float a) { return std::exp(-a * a); }
float sat(float a) { return std::clamp(a, 0.f, 1.f); }
std::mt19937 rng(30127);
float random(float a, float b) { return mix(a, b, rng() / 4294967296.f); }
constexpr Vec amber{1, .58f, .23f}, silver{1, .987f, .95f};

// Tileable turbulence shared by cloud, mist and breaking waves.
constexpr int size = 512;
float field[size][size];
void turbulence() {
    float knots[128][128];
    for (int n = 4; n <= 128; n *= 2) {
        for (auto& row : knots)
            for (float& value : row) value = random(-1, 1);
        float amplitude = std::pow(4.f / n, .72f);
        for (int j = 0; j < size; ++j)
            for (int i = 0; i < size; ++i) {
                float x = i * float(n) / size, y = j * float(n) / size;
                int u = int(x), v = int(y);
                auto row = [&](int k) { return mix(knots[k][u], knots[k][(u + 1) % n], fade(0, 1, x - u)); };
                field[j][i] += amplitude * mix(row(v), row((v + 1) % n), fade(0, 1, y - v));
            }
    }
}
float noise(float x, float y) {
    constexpr int mask = size - 1;
    int i = int(std::floor(x)), j = int(std::floor(y));
    auto row = [&](int k) { return mix(field[k & mask][i & mask], field[k & mask][(i + 1) & mask], x - i); };
    return mix(row(j), row(j + 1), y - j);
}

struct Weather {
    float t, phase, a, clear, light, gate, gust;
    Weather(float time, float seconds) : t(time), phase(seconds / period), a(tau * phase) {
        clear = fade(-4.9f, -1.6f, t);
        float burst = fade(-3.6f, -2.16f, t) * fade(-.22f, -2.16f, t);
        light = .53f + .47f * clear + .085f * burst + .023f * std::sin(a);
        gate = fade(-3.75f, -2.72f, t)
               * (1 + .52f * burst + .078f * std::sin(3 * a) + .051f * std::sin(7 * a + .6f));
        gust = .5f + .3f * std::sin(a + .7f) + .2f * std::sin(2 * a);
    }
    // Blend two passes a period apart. Both drift in the same direction.
    float wind(float x, float y, float distance) const {
        x += distance * phase;
        return mix(noise(x, y), noise(x - distance, y), fade(0, 1, phase));
    }
};

// Evaluate the large-scale atmospheric lighting on a sparse grid. The high
// cloud moves along the diagonal gap. Two lower layers pass through the piers.
void atmosphere(const Weather& s) {
    constexpr int step = 5;
    struct Air {
        float gain, mist, veil;
    };
    Air line[2][width / step + 1];
    auto sample = [&](int j) {
        float y = j * step / scale;
        for (int i = 0; i <= width / step; ++i) {
            float x = i * step / scale;
            float gap = y + .43f * (x - 1100) - 196;
            float high = s.wind(.69f * x, gap * 1.51f, 144);
            float cloud = s.wind(x * 1.14f + 23 * high, 2.5f * gap + 39 * high, 278);
            float split = bell(gap / 96) * bell((x - 1207) / 445);
            float light = s.light;
            float mist = 0, veil = 0;
            if (y < 570) {
                float delay = std::clamp(.003f * (x - 1170) + .56f * high, -1.9f, 1.5f);
                float opening = fade(-4.65f, -2.03f, s.t + delay);
                float wisp = s.wind(2.83f * x + 45 * cloud, 4.82f * gap + 38 * high, 485);
                float shadow = .24f * high + .15f * cloud + .095f * wisp;
                float ray = x + .99f * y - 1345 - 43 * std::sin(s.a + .5f);
                float beams = bell(ray / 60) + .63f * bell((ray + 133) / 32) + .38f * bell((ray + 210) / 12);
                float shine = beams * opening * fade(65, 250, y) * fade(561, 289, y);
                float bank = split * (.62f * (1 - opening) + .12f * cloud - .05f * high);
                light += fade(563, 274, y) * s.light * (shadow * .83f - bank * .8f) + .27f * shine;
                mist += 14 * shine;
            }
            if (y > 370 && y < 830) {
                float far = s.wind(x * .63f, y * 4.3f, 155);
                float pier = 720 - .083f * x + 6 * far;
                float near = s.wind(1.06f * x, 5.6f * (y - pier) + 35 * far, 350);
                float reef = bell((y - 618) / 54) * fade(1060, 1420, x);
                float bridge = bell((y - pier) / 53) * fade(1210, 895, x);
                float shore = bell((y - 555 + 12 * far) / 79) * fade(1108, 642, x);
                float opening = 1 - s.clear;
                mist += std::max(-11.f, shore * (16 * far + 8 * near + 16 * opening)
                                            + bridge * (7 * far + 9 * near) + reef * 10 * far)
                        * fade(370, 437, y) * fade(830, 770, y);
                veil = (bridge + reef) * std::max(.22f, .86f + .46f * far + .39f * near)
                       * (s.light * 11 + 29 * opening);
            }
            line[j % 2][i] = {light, mist, veil};
        }
    };
    sample(0);
    for (int j = 0; j < height; ++j) {
        int k = j / step;
        if (j % step == 0) sample(k + 1);
        float v = float(j % step) / step;
        auto at = [&](int i) {
            Air p = line[k % 2][i], q = line[1 - k % 2][i];
            return Air{mix(p.gain, q.gain, v), mix(p.mist, q.mist, v), mix(p.veil, q.veil, v)};
        };
        Air left = at(0);
        for (int i = 0; i < width; i += step) {
            Air right = at(i / step + 1);
            for (int m = 0; m < step; ++m) {
                int idx = j * width + i + m;
                float u = float(m) / step;
                RGB p = plate[idx];
                float air = fade(17, 68, p.g);
                float light = mix(s.light, mix(left.gain, right.gain, u), .29f + .71f * air);
                float fog = mix(left.mist, right.mist, u) * air + mix(left.veil, right.veil, u);
                float excess = std::max(0.f, p.g * light - 212);
                frame[idx] = rgb(color(p) * light + silver * (fog - .67f * excess));
            }
            left = right;
        }
    }
}

template <typename Paint> void patch(float x, float y, float w, float h, Paint paint) {
    int left = std::max(0, int((x - w) * scale)), right = std::min(width, int((x + w) * scale) + 1);
    int top = std::max(0, int((y - h) * scale)), bottom = std::min(height, int((y + h) * scale) + 1);
    for (int j = top; j < bottom; ++j)
        for (int i = left; i < right; ++i) {
            int n = j * width + i;
            frame[n] = rgb(paint(color(frame[n]), i / scale - x, j / scale - y, plate[n]));
        }
}

void lanterns(const Weather& s) {
    constexpr Point lamps[] = {{104, 656}, {242, 637}, {387, 618}, {516, 601}, {623, 587}, {711, 575},
                               {783, 567}, {843, 561}, {893, 556}, {934, 552}, {968, 549}, {997, 546}};
    int index = 0;
    for (auto [x, y] : lamps) {
        float depth = 1.02f - .00064f * x;
        float t = s.t + 5.24f - .139f * index++;
        float flame = fade(0, .28f, t)
                      * (1 + 1.4f * bell((t - .33f) / .23f) + .18f * std::sin(11 * s.a + x)
                         + .12f * std::sin(17 * s.a + y));
        patch(x, y - 2 * depth, 42 * depth, 42 * depth, [&](Vec c, float u, float v, RGB) {
            u /= depth;
            v /= depth;
            float r = sq(u) + sq(v);
            float halo = 47 * std::exp(-r / 175) + 73 * std::exp(-r / 21);
            float core = bell((u + .31f * v) / 1.48f) * bell(v / 3.1f);
            return c + (amber * halo + Vec{221, 174, 102} * core) * flame;
        });
    }
    constexpr Point windows[] = {{887, 475},  {943, 475},  {1002, 414}, {1018, 459}, {1039, 427},
                                 {1055, 384}, {1094, 407}, {1105, 465}, {1124, 353}, {1142, 438},
                                 {1149, 439}, {1154, 350}, {1178, 307}, {1178, 327}, {1215, 400},
                                 {1218, 329}, {1247, 374}, {1262, 286}, {1279, 397}, {1334, 370},
                                 {1347, 369}, {1358, 368}, {1370, 365}, {1375, 277}};
    for (auto [x, y] : windows) {
        float t = s.t + 3.1f - .004f * std::abs(x - 1020) - .005f * (490 - y) + .32f * std::cos(x);
        float on = fade(0, .54f, t);
        float flicker = on * (1 + .27f * std::sin(s.a * 3 + x) + .18f * std::sin(s.a * 7 + y));
        patch(x, y, 17, 18, [&](Vec c, float u, float v, RGB p) {
            float warmth = fade(13, 41, p.r - p.b) * bell(u / 5) * bell(v / 6);
            float glow = 21 * bell(u / 7) * bell(v / 8) + 58 * bell(u / 1.3f) * bell(v / 2.5f);
            return c * (1 + (.4f * flicker - .74f * (1 - on)) * warmth) + amber * (glow * flicker);
        });
    }
    patch(1024, 539, 97, 100, [&](Vec c, float x, float y, RGB p) {
        float tint = fade(9, 43, p.r - p.b) * bell(x / 34) * mix(.84f, .36f, fade(5, 53, y));
        float beam = bell(x / 22) * bell(y / 26);
        float back = fade(99, 76, y);
        float glow = beam * 45 + 20 * bell(x / 47) * bell(y / 40);
        return c * (1 + back * (s.gate - 1) * std::max(tint, .82f * beam)) + amber * (glow * s.gate);
    });
}

namespace sea {
// The period of each band divides the loop. Project the inlet onto a
// horizontal plane and use the deep-water dispersion relation to set the
// wavelength. Store sine/cosine coefficients for height and both slopes.
constexpr int top = 992, stride = 4, bands = 9;
struct Mode {
    Vec sn, cs;
};
struct Spectrum {
    Mode modes[bands];
};
Spectrum spectrum[height - top][width / stride + 1];
struct Bank {
    float opacity, surf;
};
Bank bank[height - top][width];
constexpr Point foreshore[] = {{0, 744},   {21, 754},  {40, 771},  {94, 769},  {135, 784}, {190, 790},
                               {218, 813}, {252, 829}, {282, 819}, {305, 823}, {348, 856}, {383, 848},
                               {440, 870}, {479, 860}, {553, 865}, {647, 900}, {740, 914}};
constexpr Point shoals[] = {{0, 818},    {322, 818},  {389, 807},  {427, 805},  {492, 808},
                            {593, 811},  {720, 808},  {1050, 940}, {1251, 815}, {1380, 804},
                            {1472, 798}, {1526, 799}, {1600, 810}};
constexpr Point coast[] = {{0, 780},    {385, 758},  {600, 742},  {779, 709}, {923, 645},
                           {1010, 630}, {1159, 648}, {1288, 658}, {1600, 658}};

template <size_t N> float profile(float x, const Point (&line)[N]) {
    for (size_t i = 1; i < N; ++i) {
        auto p = line[i - 1], q = line[i];
        if (x <= q.x) return mix(p.y, q.y, (x - p.x) / (q.x - p.x));
    }
    return line[N - 1].y;
}

void prepare() {
    // Fill the mooring and the old reflection with adjacent sea before
    // placing the moving vessel and its reflection over the new surface.
    frame = plate;
    for (int i = 0; i < width; ++i) {
        float x = i / scale, cliff = profile(x, foreshore), far = profile(x, coast);
        float ledge = profile(x, shoals);
        for (int j = top; j < height; ++j) {
            int idx = j * width + i;
            float y = j / scale;
            Vec c = color(frame[idx]);
            float gate = bell((x - 1024 - .035f * (y - 630)) / (19 + .132f * (y - 630)));
            float sail = fade(47, 32, std::abs(x - 1146)) * fade(686, 696, y) * fade(804, 771, y);
            if (sail > 0) c = mix(c, color(frame[idx + 121]), sail);
            if (gate > .001f) {
                Vec water = mix(color(frame[idx - 136]), color(frame[idx + 106]), fade(1051, 1022, x));
                c = mix(c, water, sat(1.68f * gate) * fade(621, 635, y) * fade(885, 823, y));
            }
            float open = fade(far - 12, far + 40, y) * fade(cliff + 2, cliff - 5, y);
            // Hold the basalt ridges still. Bright foam can wash over their feet.
            float reefs = fade(1190, 1380, x) * fade(651, 675, y) * fade(707, 694, y)
                          + fade(1320, 1540, x) * fade(768, 798, y) * fade(824, 809, y)
                          + bell((x - 431) / 92) * bell((y - 810) / 12);
            float water = open * (1 - sat(reefs) * fade(46, 21, c.y));
            float near = bell((y - ledge) / 10) * (fade(657, 492, x) + fade(1235, 1420, x));
            float edge = bell((y - cliff + 5) / 15) * fade(750, 450, x);
            float outer = bell((y - 689 + .00016f * sq(x - 1476)) / 10) * fade(1165, 1400, x);
            float foam = sat(near + edge + outer);
            bank[j - top][i] = {water, foam};
            plate[idx] = rgb(c);
        }
    }
    // Preserve the broad painted shadows, replacing fixed whitecaps with
    // moving facets. Where the tide meets a reef, keep the engraved edges.
    frame = plate;
    for (int j = top; j < height; ++j)
        for (int i = 0; i < width; ++i) {
            auto b = bank[j - top][i];
            if (b.opacity <= 0) continue;
            Vec average{};
            for (int v = -10; v <= 10; v += 2)
                for (int u = -9; u <= 9; u += 3)
                    average = average
                              + color(frame[std::clamp(j + v, 0, height - 1) * width
                                            + std::clamp(i + u, 0, width - 1)]);
            int n = j * width + i;
            plate[n] = rgb(mix(color(frame[n]), average * (1 / 77.f), b.opacity * (.67f - .35f * b.surf)));
        }

    constexpr float heights[bands] = {1.78f, .91f, .47f, .33f, .19f, .14f, .1f, .09f, .067f};
    for (int b = 0; b < bands; ++b) {
        float length = 540.f / sq(b + 2), k = tau / length;
        for (int wave = 0; wave < 5; ++wave) {
            float heading = wave == 4 ? random(.19f, .64f) : random(-.54f, .19f);
            float kx = k * std::sin(heading), kz = k * std::cos(heading), offset = random(0, tau);
            for (int j = top; j < height; ++j) {
                float d = 260 / (j / scale - 500);
                float amp = heights[b] * .47f * fade(.78f, 2.35f, length * .26f / (d * d));
                if (amp == 0) continue;
                // Along a row the phase increment is constant.
                float start = offset - 998 * d * kx + 1000 * (1 - d) * kz;
                float step = stride * d * kx / scale, dx = std::cos(step), dy = std::sin(step);
                float sn = amp * std::sin(start), cs = amp * std::cos(start);
                for (auto& point : spectrum[j - top]) {
                    Mode& m = point.modes[b];
                    m.cs = m.cs + Vec{sn, kx * cs, kz * cs};
                    m.sn = m.sn + Vec{-cs, kx * sn, kz * sn};
                    float next = sn * dx + cs * dy;
                    cs = cs * dx - sn * dy;
                    sn = next;
                }
            }
        }
    }
}
struct Tide {
    float sn[bands], cs[bands];
    explicit Tide(float a) {
        for (int b = 0; b < bands; ++b) {
            sn[b] = std::sin((b + 2) * a);
            cs[b] = std::cos((b + 2) * a);
        }
    }
    Vec at(int i, int j) const {
        Vec out{};
        auto& node = spectrum[j - top][i];
        for (int b = 0; b < bands; ++b) {
            auto& m = node.modes[b];
            out = out + m.cs * cs[b] + m.sn * sn[b];
        }
        return out;
    }
    Vec sample(float x, float y) const {
        float u = x * scale / stride, v = y * scale;
        int i = int(u), j = int(v);
        auto row = [&](int n) { return mix(at(i, n), at(i + 1, n), u - i); };
        return mix(row(j), row(j + 1), v - j);
    }
};

void draw(const Weather& s, const Tide& tide) {
    for (int j = top; j < height; ++j) {
        float y = j / scale, depth = (y - 624) / 276;
        float distance = fade(628, 737, y);
        float shine = fade(900, 730, y) * fade(621, 649, y);
        float center = 1023 + 9 * depth;
        float breadth = 9 + 28 * depth;
        Vec l = tide.at(0, j);
        for (int i = 0; i < width; i += stride) {
            Vec r = tide.at(i / stride + 1, j);
            for (int k = 0; k < stride; ++k) {
                int idx = j * width + i + k;
                float x = (i + k) / scale;
                Bank shore = bank[j - top][i + k];
                if (shore.opacity <= 0 && std::abs(x - center) > 100) continue;
                auto [h, sx, sz] = mix(l, r, float(k) / stride);
                // A surface normal facing the bright cut in the clouds
                // reflects a narrow band of pewter. The reverse side stays dark.
                float chop = noise(15 * x + size * s.phase * 2, 29 * y - size * s.phase * 4 + 19 * h);
                float slope = sz + sx * (1000 - x) / 1000 + .051f * chop;
                float facet = fade(.02f, .19f, slope);
                float silverPath = bell((x - 1138) / 161) * shine;
                float lip = fade(.03f, .17f, slope) * fade(.26f, .155f, slope);
                float wave = h * 1.9f - 27 * slope - 4 + facet * 18 + (10 + 34 * silverPath) * lip + chop * 4;
                float surge = fade(-.06f, .15f, slope + .043f * h);
                float foam = shore.surf * (16 * surge + 58 * lip - 8);
                Vec c = color(frame[idx]);
                c = c + silver * (s.light * shore.opacity * ((.37f + .63f * distance) * wave + foam));
                if (std::abs(x - center) < 140) {
                    // Disturb the reflected gate horizontally by the transverse
                    // slope. Vertical foreshortening breaks it into flecks.
                    float dx = (x - center) / breadth + sx * 12 + .14f * h + .17f * chop;
                    float path = bell(dx) * shine * s.gate;
                    float flick = fade(-.02f, .13f, slope) * fade(.23f, .14f, slope);
                    c = c + Vec{1, .75f, .39f} * (path * (16 + 173 * flick));
                }
                frame[idx] = rgb(c);
            }
            l = r;
        }
    }
}
} // namespace sea

// A small supersampled tile keeps the narrow rigging and the tips of the
// gulls' wings intact between frames. All vertices are projected before fill.
struct Tile {
    static constexpr int ss = 3, side = 188;
    RGB pixels[side * ss][side * ss];
    int left, top;
    void begin(float x, float y) {
        left = int(x * scale) - side / 2;
        top = int(y * scale) - side / 2;
        for (auto& row : pixels) std::fill_n(row, side * ss, RGB{});
    }
    void face(std::initializer_list<Point> shape, Vec tint) {
        float lo = height, hi = 0;
        for (auto p : shape) {
            lo = std::min(lo, p.y);
            hi = std::max(hi, p.y);
        }
        int first = std::max(0, int((lo * scale - top) * ss));
        int last = std::min(side * ss, int((hi * scale - top) * ss) + 1);
        RGB ink = rgb(tint);
        for (int j = first; j < last; ++j) {
            float y = (top + (j + .5f) / ss) / scale;
            int cuts[16], n = 0;
            auto a = *(shape.end() - 1);
            for (auto b : shape) {
                if ((a.y > y) != (b.y > y)) {
                    float x = mix(a.x, b.x, (y - a.y) / (b.y - a.y));
                    cuts[n++] = std::clamp(int((x * scale - left) * ss + .5f), 0, side * ss);
                }
                a = b;
            }
            std::sort(cuts, cuts + n);
            for (int i = 0; i < n; i += 2) std::fill(pixels[j] + cuts[i], pixels[j] + cuts[i + 1], ink);
        }
    }
    void line(Point a, Point b, float width, Vec tint) {
        float dx = b.x - a.x, dy = b.y - a.y;
        float r = .5f * width / std::max(.001f, std::hypot(dx, dy));
        float x = r * dy, y = -r * dx;
        face({{a.x + x, a.y + y}, {b.x + x, b.y + y}, {b.x - x, b.y - y}, {a.x - x, a.y - y}}, tint);
    }
    void paint(float opacity = 1) const {
        for (int j = 0; j < side; ++j)
            for (int i = 0; i < side; ++i) {
                int count = 0;
                Vec c{};
                for (int v = 0; v < ss; ++v)
                    for (int u = 0; u < ss; ++u) {
                        RGB p = pixels[ss * j + v][ss * i + u];
                        if (!p.r) continue;
                        c = c + color(p);
                        ++count;
                    }
                if (!count || j + top < 0 || j + top >= height || i + left < 0 || i + left >= width) continue;
                RGB& p = frame[(j + top) * width + i + left];
                float f = opacity / (ss * ss);
                p = rgb(color(p) * (1 - count * f) + c * f);
            }
    }
} tile;

void lateen(const Weather& s, const sea::Tide& tide) {
    // Sail in from the headland, then ride the swell at anchor. Sample
    // displacement along the keel so short ripples cannot tip the boat.
    float a = s.a, approach = fade(-.18f, -6.2f, s.t);
    float x = 1145 + 8 * std::sin(a) + 2.2f * std::sin(2 * a + .7f) + 96 * approach;
    float y = 759 + 1.8f * std::cos(a) - 9 * approach;
    float lift = 0, trim = 0;
    for (int i = -4; i <= 4; ++i) {
        float h = tide.sample(x + i * 5, y).x;
        lift += h / 9;
        trim += i * h / 300;
    }
    y -= lift;
    float roll = .084f * std::sin(2 * a + .4f) + .043f * std::cos(3 * a) - .09f * s.gust;
    float yaw = .14f + .13f * std::sin(a - .73f);
    float sn = std::sin(roll), cs = std::cos(roll);
    auto project = [&](float u, float v, float z) {
        float h = v * cs - z * sn + trim * u;
        float d = z * cs + v * sn;
        float depth = 1 / (1 - (d * std::cos(yaw) + u * std::sin(yaw)) / 1000);
        return Point{960 + (x - 960 + u * std::cos(yaw) - d * std::sin(yaw)) * depth,
                     500 + (y - 500 - h) * depth};
    };
    tile.begin(x, y - 27);
    Vec ink = Vec{14, 14, 15} * s.light;
    auto spar = [&](Point p, Point q, float w) { tile.line(p, q, w, ink); };
    Point bow = project(-27, 12, 0), stern = project(25, 8, 0), mast = project(-4, 58, 0);
    spar(bow, mast, .39f);
    spar(mast, stern, .33f);
    spar(project(-34, 5, 0), project(33, 65, 0), 1.04f);
    spar(project(-4, 4, 0), mast, 1.76f);

    // A triangular sail suspended from its sloping yard. The clew is
    // sheeted to the stern. Pressure bows the cloth between the three corners.
    auto sail = [&](float u, float v) {
        float r = 1 - v, sag = u * r, edge = 4 * v * sag;
        float pressure = (8 + 6 * s.gust) * sag * v * (1 - u) * r * 26;
        float ripple = edge * std::sin(12 * u + 7 * v - 5 * a);
        return project(mix(-20 + 49 * u, 22.f, v) - edge * (4.4f + 2 * s.gust) + .76f * ripple,
                       mix(13 + 46 * u, 11.5f, v) + 2 * edge + .76f * std::sin(u * 9 + a * 4) * v * r,
                       pressure + 1.35f * ripple);
    };
    constexpr int panels = 16;
    for (int j = 0; j < panels; ++j)
        for (int i = 0; i < panels; ++i) {
            float u = float(i) / panels, v = float(j) / panels, d = 1.f / panels;
            float lit = 3 * std::sin(6 * u + 2 * v + a) + 1.7f * std::sin(19 * u - 4 * v - 3 * a) + v * 4;
            tile.face({sail(u, v), sail(u + d, v), sail(u + d, v + d), sail(u, v + d)}, ink + silver * lit);
        }
    spar(sail(0, 1), stern, .42f);
    spar(project(-4, 4, 4), mast, 1.32f);
    tile.face({bow, project(-14, 8, 6), project(3, 7, 7), stern, project(19, -.7f, 1), project(-13, -1, 1),
               project(-22, 3, 2)},
              ink);
    tile.line(bow, project(-10, 6, 7), .63f, ink + silver * 18);
    spar(project(22, 6, 0), project(22, 13, 0), 1.25f);
    spar(project(7, 6, 3), project(8, 12, 3), 2.8f);
    Point lamp = project(22, 12, 0);

    // Reflect the same projected silhouette around the local waterline.
    // Broken facets reveal the glint of a small lantern at the stern.
    patch(x, y, 105, 57, [&](Vec c, float u, float v, RGB) {
        if (v < -3) return c;
        Vec w = tide.sample(x + u, y + v);
        float h = v + std::clamp(w.x - lift, -2.f, 2.f);
        if (h < -.8f) return c;
        float chop = noise(5 * u + size * s.phase, 30 * v - size * s.phase * 4);
        int i = int(((x + u + 84 * w.y + 3 * chop) * scale - tile.left) * tile.ss);
        int j = int(((y - h * (1.6f + 3 * w.z) + 35 * w.z + chop * 2) * scale - tile.top) * tile.ss);
        float shade = .46f * bell(u / 29) * bell(h / 9);
        if (i >= 0 && i < tile.side * tile.ss && j >= 0 && j < tile.side * tile.ss && tile.pixels[j][i].r)
            shade += .36f * fade(49, 5, h);
        float lantern = bell((x + u - lamp.x + 58 * w.y) / 5) * bell((v - 9) / 12) * fade(.02f, .15f, w.z);
        float wake = bell((h - 2 - .05f * u + chop * 1.6f) / 1.68f) * fade(-37, -27, u) * fade(88, 20, u);
        return c * (1 - shade) + amber * (lantern * 105)
               + silver * (wake * (24 + 36 * approach) * fade(-.4f, .34f, chop));
    });
    tile.paint();
    patch(lamp.x, lamp.y, 13, 13, [&](Vec c, float u, float v, RGB) {
        float r = sq(u) + sq(v);
        return c
               + amber
                     * ((.96f + .1f * std::sin(9 * a))
                        * (33 * std::exp(-r / 31) + 210 * std::exp(-r / 1.1f)));
    });
}

// The wave runs up each reef, throws a fan of spindrift, then drains back.
struct Reef {
    float x, y, r, offset;
};
constexpr Reef reefs[] = {
    {1424, 679, 33, .21f}, {1524, 795, 24, .79f}, {402, 809, 21, .48f}, {279, 825, 15, .03f}};
struct Drop {
    float start, x, vx, vy, bright;
};
std::vector<Drop> spray;

void breakers(const Weather& s) {
    for (auto reef : reefs) {
        float r = reef.r;
        float t = std::fmod(s.phase * period + reef.offset * 4, 4.f);
        if (t > 2.55f) continue;
        float strength = .85f + .22f * std::cos(s.a + 9 * reef.offset);
        float rise = fade(.18f, .72f, t) * fade(1.72f, .69f, t);
        float drift = fade(.58f, 2.4f, t);
        float wash = fade(0, .4f, t) * fade(2.55f, .7f, t);
        patch(reef.x, reef.y, 3 * r, 1.86f * r, [&](Vec c, float u, float v, RGB) {
            float n = noise(7 * u + 160 * t, 10 * v + 122 * t);
            float f = noise(25 * u + 39 * n, 30 * v + 107 * t + 35 * n);
            float h = -v / r;
            float along = u / r + .9f * h + .63f * drift;
            float shell = bell((along + .23f * n) / .94f);
            float crest = rise * (.71f + .25f * n + .23f * f) * shell * strength;
            float plume = fade(-.13f, .14f, h) * fade(crest + .27f, crest - .11f, h) * shell * rise;
            float foam =
                bell((v + r * (.08f + .22f * rise - .14f * drift) + 2.9f * n + 1.5f * f) / (2 + 4 * wash));
            float tongue = bell((along + 1.7f * fade(.52f, 0, t)) / (1.25f + drift));
            float white = wash * foam * tongue + plume * .83f;
            return c + silver * (white * strength * s.light * (49 + 19 * n + 24 * f));
        });
        for (auto p : spray) {
            float age = t - p.start;
            if (age < 0 || age > 1.32f) continue;
            float h = age * (p.vy - 3.38f * age);
            if (h < 0) continue;
            float px = reef.x + r * (p.x + p.vx * age - .74f * age * age);
            float py = reef.y - h * r * strength;
            float light = .52f * p.bright * (r / 33) * fade(0, .18f, age) * fade(1.3f, .57f, age) * s.light;
            patch(px, py, 1.5f, 1.5f, [&](Vec c, float u, float v, RGB) {
                return c + silver * (light * bell(u / .55f) * bell(v / .7f));
            });
        }
    }
}

// A few gulls drift out from the belfry and bank into the low cloud.
// The outer wing lags behind the shoulder during a stroke.
void gulls(const Weather& s) {
    for (int k = 0; k < 3; ++k) {
        float q = (s.phase * period - .18f - .49f * k) / 6.72f;
        if (q <= 0 || q >= 1) continue;
        float a = q * tau;
        float beat = a * (16 + k) + k * 1.26f;
        float flap = fade(-.11f, .76f, std::cos(3 * a + k));
        float bank = .38f * std::cos(1.8f * a + .43f * k);
        float sn = std::sin(bank), cs = std::cos(bank);
        float span = (10.8f - k * 1.46f) * (1 + .49f * std::sin(a / 2));
        float cx = 1188 - 703 * q - 64 * std::sin(.5f * a);
        float cy = 217 + 142 * q - 25 * std::sin(.5f * a) + 17 * std::sin(1.5f * a + k) - 10 * k
                   + flap * std::cos(beat);
        tile.begin(cx, cy);
        Vec ink = Vec{20, 20, 21} * s.light;
        float yaw = .72f + .36f * std::sin(a - .9f);
        auto project = [&](float side, float forward, float up) {
            float cross = side * cs - up * sn;
            float x = forward * std::cos(yaw) - cross * std::sin(yaw);
            float depth = cross * std::cos(yaw) + forward * std::sin(yaw);
            return Point{cx - span * x, cy - span * (up * cs + side * sn + .21f * depth)};
        };
        for (int dir : {-1, 1}) {
            auto wing = [&](float u, float v) {
                float arm = .36f + .71f * flap * std::sin(beat);
                float tip = -.22f + .86f * flap * std::sin(beat - .87f);
                float p = std::min(u, .47f), d = u - p;
                return project(dir * (p * std::cos(arm) + d * std::cos(tip)), v,
                               p * std::sin(arm) + d * std::sin(tip) - .24f * v);
            };
            tile.face({wing(0, .07f), wing(.44f, .18f), wing(.69f, .12f), wing(1.07f, -.19f),
                       wing(.61f, -.08f), wing(.39f, -.086f), wing(0, -.12f)},
                      ink);
        }
        tile.face({project(0, .45f, 0), project(0, .21f, .083f), project(0, -.14f, .074f),
                   project(-.1f, -.39f, 0), project(.1f, -.39f, 0), project(0, .05f, -.105f)},
                  ink);
        tile.paint(.92f * fade(0, .14f, q) * fade(1, .62f, q) * s.clear);
    }
}

void setup() {
    turbulence();
    sea::prepare();
    for (int i = 0; i < 445; ++i)
        spray.push_back({random(.22f, .56f), random(-.65f, .49f), random(-1.92f, .47f), random(.65f, 4.13f),
                         random(18, 105)});
}
void draw(float t, float seconds) {
    Weather s(t, seconds);
    atmosphere(s);
    lanterns(s);
    gulls(s);
    sea::Tide tide(s.a);
    sea::draw(s, tide);
    breakers(s);
    lateen(s, tide);
}
} // namespace
int main(int argc, char** argv) { return render(argc, argv, setup, draw); }
