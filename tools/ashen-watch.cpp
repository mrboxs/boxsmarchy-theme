// Ashen Watch. Geometry is specified in a 1600 x 900 view of the 4K still.
#include "live-wallpaper.hpp"

namespace {
std::mt19937 rng(71224);
float random(float lo, float hi) {
    return lo + (hi-lo) * (rng() / 4294967296.f);
}
float mix(float a, float b, float f) { return a + (b-a)*f; }
float bell(float x) { return std::exp(-x*x); }

// Turbulence on a coarse grid. Blend two wind-driven samples a period apart
// so the derivatives match across the cut without reversing the wind.
constexpr int step = 4, cols = width/step + 1, rows = height/step + 1;
struct Clouds {
    static constexpr int pitch = cols + 384;
    float field[rows][pitch]{};

    void build() {
        float grid[128][256];
        for (int octave = 0; octave < 6; ++octave) {
            for (auto& line : grid)
                for (float& v : line) v = random(-1, 1);
            float amp = std::pow(.57f, octave);
            for (int y = 0; y < rows; ++y) {
                for (int x = 0; x < pitch; ++x) {
                    // Stretch the eddies along the prevailing wind.
                    float u = x * (1 << octave) / 53.f;
                    float v = (y + .085f*x + 4*field[y][x]) * (1 << octave) / 20.f;
                    int i = int(u) % 256, j = int(std::floor(v)+1024) % 128;
                    float a = fade(0, 1, u-std::floor(u)), b = fade(0, 1, v-std::floor(v));
                    auto row = [&](int n) { return mix(grid[n][i], grid[n][(i+1)%256], a); };
                    field[y][x] += amp*mix(row(j), row((j+1)%128), b);
                }
            }
        }
    }

    float wind(int x, int y, float phase, float distance) const {
        auto sample = [&](float u) {
            int i = int(u);
            return mix(field[y][i], field[y][i+1], u-i);
        };
        float u = x + 192 - distance*phase;
        return mix(sample(u), sample(u+distance), fade(0, 1, phase));
    }
} clouds;

// Independent optical depths for high cloud and two banks of valley mist.
// The nearest rock faces and the knight occlude the mist.
struct Lighting { float gain, haze, cover; };
Lighting light[rows][cols];
struct Surface { float air, silver; };
Surface surface[height*width];

void measure() {
    // Continue the adjacent grain through the three original bird silhouettes.
    // Their moving counterparts are projected into this sky after lighting.
    frame = plate;
    struct SkyPatch { int x, y, w, h; };
    for (SkyPatch p : {SkyPatch{279, 622, 37, 28}, {365, 715, 30, 13}, {441, 805, 24, 13}}) {
        for (int y = -2*p.h; y <= 2*p.h; ++y) {
            for (int x = -2*p.w; x <= 2*p.w; ++x) {
                int i = (p.y+y)*width + p.x+x;
                RGB a = plate[i], b = frame[i-2*p.w], c = frame[i+2*p.w];
                float f = fade(2.65f, 1.15f, sq(float(x)/p.w) + sq(float(y)/p.h));
                b = {channel(.5f*(c.r+b.r)), channel(.5f*(c.g+b.g)), channel(.5f*(c.b+b.b))};
                plate[i] = {channel(mix(a.r,b.r,f)), channel(mix(a.g,b.g,f)), channel(mix(a.b,b.b,f))};
            }
        }
    }
    clouds.build();
    for (int i = 0; i < width*height; ++i) {
        float x = (i%width)/scale, y = (i/width)/scale;
        float g = plate[i].g;
        float ledge = fade(717, 771, x) * fade(615, 650, y);
        float rock = fade(860, 930, x) * fade(545, 640, y);
        float air = (1-std::max(ledge, rock)) * fade(21, 67, g);
        float steel = fade(925, 1000, x) * fade(1250, 1100, x)
                    * fade(296, 325, y) * fade(666, 628, y) * fade(69, 155, g);
        surface[i] = {air, steel};
    }
}

// Soft light behind the clouds. The moon comes out from under a thick cloud
// in the intro. As the gap travels, it picks out the crest, gauntlets and blade.
void illuminate(float t, float phase) {
    float a = tau*phase;
    float cover = 1 - fade(-4.85f, -2.1f, t);
    float burst = fade(-3.8f, -2.55f, t) * (1-fade(-2.55f, -.25f, t));
    float gap = .57f*std::sin(a) + .37f*std::sin(2*a-.28f) + .24f*std::sin(3*a);
    float moon = .27f*gap - .76f*cover + .4f*burst;
    float glint = .34f*bell((phase-.29f)/.094f) + .67f*burst;
    float gleamY = t < 0 ? 290 + 196*(t+3.65f) : 290 + 1600*(phase-.18f);

    for (int j = 0; j < rows; ++j) {
        float y = j*step/scale;
        for (int i = 0; i < cols; ++i) {
            float x = i*step/scale;
            float sky = clouds.wind(i, j, phase, 48);
            float halo = bell((x-400)/218) * bell((y-309)/124);
            float veil = bell((x-400)/72) * bell((y-309)/50);
            float shadow = fade(1250, 710, x) * fade(553, 379, y);
            float skyGain = (.2f*sky + .06f*gap)*shadow*fade(15, 350, y);
            float shaft = bell((x-400 - .54f*(y-309))/122) * bell((y-485)/180);
            float gain = skyGain + moon*(.46f*halo + .24f*shaft)
                       + (moon+.76f*cover)*.46f*veil - cover*.16f + burst*.075f;
            float edge = t - .009f*(x-400) + .017f*(y-309) + .21f*sky;
            float bank = fade(.12f, .78f, veil) * (1-fade(-4.1f, -3.08f, edge));
            float fog = 0;
            gain = mix(gain, -.91f, bank);
            if (y > 390 && x < 1030) {
                float far = clouds.wind(i, rows-1-j, phase, 88);
                float near = clouds.wind(i, j, phase, 154);
                float high = bell((y-552 + .046f*(x-380))/78);
                float low = bell((y-729 - 39*std::sin(.006f*x))/99);
                fog = (high*(15*far + 15*cover) + low*(17*near + 6*far + 17*cover))
                    * fade(1030, 771, x) * fade(390, 481, y);
                // Break the shaft of moonlight into soft rays in the mist.
                float angle = (x-400)/(y-289);
                float rays = bell((angle-.47f-.08f*sky)/.21f)
                           + .58f*bell((angle-.85f-.09f*sky)/.09f);
                fog += (4 + 15*burst + 5*gap) * (1-cover) * rays
                     * fade(390, 458, y) * fade(630, 483, y);
            }
            light[j][i] = {gain, fog, bank*(.72f + .14f*sky)};
        }
    }
    for (int row = 0; row < height; ++row) {
        float v = float(row%step)/step;
        float specular = moon*.69f + glint*bell((row/scale-gleamY)/51);
        for (int col = 0; col < width; col += step) {
            int j = row/step, i = col/step;
            auto sample = [&](int x) {
                Lighting p = light[j][x], q = light[j+1][x];
                return Lighting{mix(p.gain,q.gain,v), mix(p.haze,q.haze,v), mix(p.cover,q.cover,v)};
            };
            Lighting left = sample(i), right = sample(i+1);
            for (int k = 0; k < step; ++k) {
                int n = row*width + col+k;
                float u = float(k)/step;
                RGB p = plate[n];
                Surface s = surface[n];
                float haze = s.air*mix(left.haze, right.haze, u);
                if (left.cover > 0 || right.cover > 0)
                    haze += plate[n-190].g*mix(left.cover,right.cover,u);
                float gain = 1 + mix(left.gain,right.gain,u) + s.silver*specular;
                frame[n] = {channel(p.r*gain + haze*.96f), channel(p.g*gain + haze),
                            channel(p.b*gain + haze*1.04f)};
            }
        }
    }
}

// The three jackdaws ride a thermal. Project the wings from a local frame
// aligned to the direction of flight, with a separate elbow and wrist beat.
struct Point { float x, y; };
struct Bird {
    float x, y, span, radius, start, roll, beats;
    void draw(float phase) const {
        float a = phase*tau, heading = a+start;
        float sn = std::sin(heading), cs = std::cos(heading);
        float depth = 1/(1 + .24f*sn);
        float initial = 1/(1 + .24f*std::sin(start));
        float turn = roll + .14f*std::sin(2*a+start);
        float flap = fade(-.38f, .85f, std::sin(3*a + beats)) * fade(.98f,.7f,std::cos(a));
        float beat = beats*a + 4*start;
        float arm = .36f + .64f*flap*std::sin(beat);
        float tip = -.21f + .8f*flap*std::sin(beat - .82f);
        float cx = x + radius*(cs*depth - std::cos(start)*initial);
        float cy = y - .22f*radius*(sn*depth - std::sin(start)*initial)
                 + 6*std::sin(2*a) + span*.032f*flap*std::sin(beat+.6f);
        float size = span*.5f*depth/initial;
        // Rasterize at 3x in a small tile to retain the narrow wing tips.
        constexpr int side = 112, ss = 3, tile = side*ss;
        int ox = int(cx*scale)-side/2, oy = int(cy*scale)-side/2;
        unsigned char mask[tile][tile]{};
        auto project = [&](float across, float along, float up) -> Point {
            float r = across*std::cos(turn) - up*std::sin(turn);
            float h = across*std::sin(turn) + up*std::cos(turn);
            float z = r*sn + along*cs;
            return {((cx + (r*cs-along*sn)*size)*scale - ox)*ss,
                    ((cy - (h+.2f*z)*size)*scale - oy)*ss};
        };
        auto paint = [&](std::initializer_list<Point> shape) {
            for (int row = 0; row < tile; ++row) {
                float scan = row+.5f, crossings[24];
                int n = 0;
                Point p = *(shape.end()-1);
                for (Point q : shape) {
                    if ((p.y>scan) != (q.y>scan))
                        crossings[n++] = mix(p.x,q.x,(scan-p.y)/(q.y-p.y));
                    p = q;
                }
                std::sort(crossings, crossings+n);
                for (int j = 0; j < n; j += 2) {
                    int l = std::clamp(int(crossings[j]+.5f),0,tile);
                    int r = std::clamp(int(crossings[j+1]+.5f),0,tile);
                    std::fill(mask[row]+l, mask[row]+r, 1);
                }
            }
        };
        for (int dir : {-1, 1}) {
            auto wing = [&](float distance, float chord) {
                float inner = std::min(distance,.48f), outer = distance-inner;
                return project(dir*(inner*std::cos(arm)+outer*std::cos(tip)),
                               chord, inner*std::sin(arm)+outer*std::sin(tip)-.46f*chord);
            };
            paint({wing(0,.08f), wing(.22f,.18f), wing(.46f,.19f), wing(.61f,.16f),
                   wing(.95f,.01f), wing(.8f,.03f), wing(1.04f,-.09f), wing(.81f,-.035f),
                   wing(1,-.15f), wing(.75f,-.08f), wing(.59f,-.095f), wing(.38f,-.12f),
                   wing(.23f,-.09f), wing(0,-.14f)});
        }
        paint({project(-.06f,-.12f,0),project(-.16f,-.42f,.01f),
               project(.16f,-.42f,.01f),project(.06f,-.12f,0)});
        paint({project(0,-.31f,0), project(0,-.08f,-.12f), project(0,.12f,-.1f),
               project(0,.27f,-.025f), project(0,.4f,-.015f), project(0,.25f,.055f),
               project(0,.18f,.09f), project(0,.09f,.055f), project(0,-.12f,.04f)});
        paint({project(-.13f,0,0),project(0,.075f,.09f),project(.13f,0,0),
               project(.09f,0,-.092f),project(0,0,-.128f),project(-.09f,0,-.092f)});
        for (int v = 0; v < side; ++v) {
            for (int u = 0; u < side; ++u) {
                int coverage = 0;
                for (int j = 0; j < ss; ++j)
                    for (int i = 0; i < ss; ++i) coverage += mask[v*ss+j][u*ss+i];
                if (!coverage || ox+u < 0 || ox+u >= width || oy+v < 0 || oy+v >= height) continue;
                RGB& p = frame[(oy+v)*width+ox+u];
                float f = coverage*(.88f-.085f*sn)/(ss*ss);
                p = {channel(mix(p.r, 12, f)), channel(mix(p.g, 12, f)), channel(mix(p.b, 14, f))};
            }
        }
    }
};
constexpr Bird flock[] = {
    {174, 393, 39, 147, 3.47f, .62f, 20},
    {228, 446, 28, 123, 3.05f, .14f, 22},
    {276, 503, 22, 105, 3.57f, .39f, 23}
};

// Light flakes settle slowly while the crosswind carries them over the ledge.
// Each flake rotates in flight. Near the camera it falls out of focus.
struct Flake {
    float x, y, depth, wind, fall, start, life, spin, light;
};
std::vector<Flake> ash;

void setup() {
    measure();
    for (int i = 0; i < 1140; ++i) {
        ash.push_back({random(-510,1600), random(-200,940), random(.66f,4.5f),
                       random(120,219), random(34,85), random(0,period), random(3,7.9f),
                       random(1.6f,4), random(32,126)});
    }
}

void driftingAsh(float seconds) {
    for (const auto& flake : ash) {
        float t = seconds - flake.start;
        if (t < 0) t += period;
        if (t >= flake.life) continue;
        float d = flake.depth;
        float roll = t*flake.spin + flake.start;
        float x = flake.x + (t*flake.wind + 19*std::sin(roll))/d;
        float y = flake.y + (t*flake.fall + 32*std::sin(.015f*x - 1.85f*t + flake.x)
                  + 14*std::cos(roll*.83f))/d;
        if (x < 0 || x > 1600 || y < 0 || y > 900) continue;
        float glow = flake.light * fade(0, .82f, t) * fade(flake.life, flake.life-1.35f, t);
        glow *= (.3f + .7f*sq(std::sin(roll))) * fade(5, 1.8f, d);
        float blur = fade(1.4f,.66f,d);
        float radius = .77f + 1.63f/d + 1.25f*blur;
        glow *= 1 - .59f*blur;
        float cs = std::cos(roll), sn = std::sin(roll);
        float thin = (.43f + .26f*std::abs(sn) + .23f*blur)*radius;
        int x0 = std::max(0,int(x*scale-radius*2)), x1 = std::min(width-1,int(x*scale+radius*2));
        int y0 = std::max(0,int(y*scale-radius*2)), y1 = std::min(height-1,int(y*scale+radius*2));
        for (int j = y0; j <= y1; ++j) {
            for (int i = x0; i <= x1; ++i) {
                float dx = i-x*scale, dy = j-y*scale;
                float v = glow*std::exp(-sq((dx*cs+dy*sn)/radius) - sq((dy*cs-dx*sn)/thin));
                RGB& p = frame[j*width+i];
                p = {channel(p.r+v*.97f), channel(p.g+v), channel(p.b+v*1.04f)};
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    return render(argc, argv, setup, [](float t, float seconds) {
        illuminate(t, seconds/period);
        for (const auto& bird : flock) bird.draw(seconds/period);
        driftingAsh(seconds);
    });
}
