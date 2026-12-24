// The Last Vow. Project the favour and the falling rose petals into the chapel.
#include "live-wallpaper.hpp"

namespace {
float bell(float x) { return std::exp(-x*x); }
struct Vec {
    float x, y, z;
    Vec operator+(Vec b) const { return {x+b.x, y+b.y, z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x, y-b.y, z-b.z}; }
    Vec operator*(float s) const { return {s*x, s*y, s*z}; }
};
float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec unit(Vec v) { return v*(1/std::sqrt(dot(v,v))); }
Vec cross(Vec a, Vec b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
Vec color(RGB p) { return {float(p.r), float(p.g), float(p.b)}; }
RGB rgb(Vec v) { return {channel(v.x), channel(v.y), channel(v.z)}; }

// Trace the painted silk at 2560 x 1440. Continue the column texture vertically
// and the edge of the cloak diagonally into the small area exposed by the wind.
struct Span { int x, top, bottom; };
void clearSilk() {
    constexpr Span upper[] = {
        {885,785,787},{904,783,788},{926,786,793},{942,782,791},{953,777,787},
        {973,760,780},{989,750,773},{1006,745,764},{1025,743,757},{1045,744,754},
        {1085,749,762},{1125,758,773},{1168,762,778},{1200,763,776},{1246,757,766},
        {1284,751,760},{1319,743,752}
    };
    constexpr Span lower[] = {
        {955,873,876},{985,870,875},{1009,862,869},{1025,851,861},{1045,834,850},
        {1061,824,842},{1078,817,831},{1090,810,818},{1116,799,814},{1134,797,814},
        {1162,800,815},{1193,806,816},{1216,799,812},{1252,778,799},{1281,763,785},
        {1301,755,771},{1319,748,760}
    };
    auto mask = [](const auto& bounds) {
        Span left = bounds[0];
        for (Span right : bounds) {
            for (int x = left.x; x < right.x; ++x) {
                float u = float(x-left.x)/(right.x-left.x);
                int top = int(left.top + u*(right.top-left.top))-3;
                int bottom = int(left.bottom + u*(right.bottom-left.bottom))+3;
                for (int y = top; y <= bottom; ++y) frame[y*width+x].r = 1;
            }
            left = right;
        }
    };
    mask(upper);
    mask(lower);
    for (int y = 725; y < 885; ++y) {
        for (int x = 880; x < 1319; ++x) {
            if (!frame[y*width+x].r) continue;
            float slope = .69f*fade(1080,1130,x);
            auto sample = [&](int dy) { return (y+dy)*width + int(x-slope*dy+.5f); };
            int a = -1, b = 1;
            while (frame[sample(a)].r) --a;
            while (frame[sample(b)].r) ++b;
            float u = fade(a,b,0);
            plate[y*width+x] = rgb(color(plate[sample(a)])*(1-u) + color(plate[sample(b)])*u);
        }
    }
}

// A two-sided triangle strip with a local depth buffer. Supersample only
// the bounds of each moving object to resolve thin edges and folded fabric.
struct Vertex { Vec p, tint; };
struct Sample { float z = -1e4f; RGB tint{}; };
void draw(const std::vector<Vertex>& mesh, int stride, float opacity = 1) {
    constexpr int aa = 3;
    int x0 = width, y0 = height, x1 = 0, y1 = 0;
    for (const auto& v : mesh) {
        int x = int(v.p.x*scale), y = int(v.p.y*scale);
        x0 = std::max(0,std::min(x0,x)); x1 = std::min(width,std::max(x1,x+1));
        y0 = std::max(0,std::min(y0,y)); y1 = std::min(height,std::max(y1,y+1));
    }
    if (x1 <= x0 || y1 <= y0) return;
    int w = (x1-x0)*aa, h = (y1-y0)*aa;
    std::vector<Sample> pixels(w*h);
    auto project = [&](Vec p) { return Vec{(p.x*scale-x0)*aa, (p.y*scale-y0)*aa, p.z}; };
    auto triangle = [&](Vertex a, Vertex b, Vertex c) {
        Vec p = project(a.p), q = project(b.p), r = project(c.p);
        Vec ab = q-p, ac = r-p;
        float det = ab.x*ac.y-ab.y*ac.x;
        if (std::abs(det) < .0001f) return;
        int l = std::max(0,int(std::min({p.x,q.x,r.x})));
        int t = std::max(0,int(std::min({p.y,q.y,r.y})));
        int right = std::min(w-1,int(std::max({p.x,q.x,r.x})));
        int bottom = std::min(h-1,int(std::max({p.y,q.y,r.y})));
        for (int y = t; y <= bottom; ++y) for (int x = l; x <= right; ++x) {
            float dx = x+.5f-p.x, dy = y+.5f-p.y;
            float u = (dx*ac.y-dy*ac.x)/det, v = (dy*ab.x-dx*ab.y)/det;
            if (u < 0 || v < 0 || u+v > 1) continue;
            Sample& s = pixels[y*w+x];
            float z = p.z+ab.z*u+ac.z*v;
            if (z > s.z) s = {z, rgb(a.tint*(1-u-v)+b.tint*u+c.tint*v)};
        }
    };
    for (int i = stride+1; i < int(mesh.size()); ++i) {
        if (i%stride == 0) continue;
        triangle(mesh[i-stride-1],mesh[i-stride],mesh[i-1]);
        triangle(mesh[i-1],mesh[i-stride],mesh[i]);
    }
    for (int y = 0; y < h; y += aa) for (int x = 0; x < w; x += aa) {
        int count = 0;
        Vec sum{};
        for (int j = 0; j < aa; ++j) for (int k = 0; k < aa; ++k) {
            Sample s = pixels[(y+j)*w+x+k];
            if (s.z > -1e4f) { sum = sum+color(s.tint); ++count; }
        }
        if (!count) continue;
        RGB& p = frame[(y0+y/aa)*width+x0+x/aa];
        float f = opacity/(aa*aa);
        p = rgb(color(p)*(1-count*f)+sum*f);
    }
}

struct Draft {
    float phase, still, gust;
};

// Two narrow strips pinned in the knot. Flexural waves travel along each
// tail. Integrating the tangent at constant arc length lets the tips pull
// back as the silk folds in depth, without stretching the weave.
void ribbon(Draft wind, bool lower, float light) {
    constexpr int segments = 180, across = 12;
    float a = wind.phase, length = lower ? 246.f : 284.f;
    float ds = length/segments;
    float lag = lower ? .16f : -.52f;
    std::vector<Vertex> mesh;
    mesh.reserve((segments+1)*(across+1));
    Vec centre{826, lower ? 470.f : 466.5f, 0};
    float prevY = 0, prevZ = 0;
    for (int i = 0; i <= segments; ++i) {
        float u = float(i)/segments;
        float bend = 8.45f*u - 2*a + lag;
        float flutter = 16.4f*u - 4*a + lag;
        float wave = (1-.55f*wind.still + .36f*wind.gust);
        float lift = 12*std::sin(a) + 5*std::sin(3*a+lag) + 32*wind.still - 17*wind.gust;
        float y = u*((lower ? 70.f : 18.f) + lift) + wave*(
                  (8+4*u)*fade(0,.25f,u)*std::sin(bend) + 3.8f*u*std::sin(flutter));
        float z = u*(9*std::sin(bend+.8f) + 3*std::sin(3*a-12*u));
        Vec tangent{-1,0,0};
        if (i > 0) {
            float dy = y-prevY, dz = z-prevZ;
            tangent = unit({-std::sqrt(std::max(.04f,ds*ds-dy*dy-dz*dz)),dy,dz});
            centre = centre + tangent*ds;
        }
        prevY = y; prevZ = z;
        float twist = .24f + 1.31f*std::sin(bend-.53f) + .27f*std::cos(flutter);
        Vec side = unit(cross(tangent,{0,0,1}));
        Vec widthAxis = side*std::cos(twist) + cross(tangent,side)*std::sin(twist);
        Vec normal = cross(widthAxis,tangent);
        float halfWidth = (lower ? 5.65f : 5.1f)*(.36f+.64f*fade(0,.19f,u))
                         * (1-.92f*fade(.75f,1,u));
        for (int j = 0; j <= across; ++j) {
            float v = 2.f*j/across-1;
            Vec p = centre + (widthAxis*v + normal*(.125f*(1-v*v)))*halfWidth;
            // Slightly rolled hems and lengthwise ridges give the silk narrow
            // glints even when the broad face is turned away from the window.
            float ridge = .13f*std::sin(8*v + .92f*std::sin(15*u)) + .05f*std::cos(16*v);
            Vec n = unit(normal + widthAxis*(.29f*v + ridge));
            float diffuse = std::abs(dot(n,{.28f,-.85f,.42f}));
            float satin = std::pow(std::abs(dot(n,{.17f,-.56f,.81f})),18.f);
            float hem = j == 0 || j == across ? 1.f : 0.f;
            Vec dye = Vec{22,10,12} + Vec{40,17,18}*diffuse + Vec{50,37,33}*satin;
            dye = dye + Vec{76,60,54}*(hem*(.34f+.66f*diffuse));
            float depth = 1800/(1800-p.z);
            p.x = 800 + (p.x-800)*depth;
            p.y = 450 + (p.y-450)*depth;
            mesh.push_back({p, dye*(light*(.55f+.45f*fade(0,.15f,u)))});
        }
    }
    draw(mesh,across+1);
}

// Light through the two lancets. Sample the soft shafts on a coarse grid,
// then resolve highlights on the actual engravings and the polished floor.
constexpr int step = 4, rows = height/step+1, cols = width/step+1;
struct Light { float gain, rays, specular; };
Light field[rows][cols];
float shafts(float x, float y, float drift) {
    float u = x + (.5f+drift)*y;
    float left = bell((u-990)/69) + .66f*bell((u-959)/13) + .38f*bell((u-1017)/24);
    float right = bell((x+(.37f+drift)*y-1267)/65);
    float cut = fade(710,522,y)*fade(0,116,y);
    return cut*(left + right*.6f);
}

void chapel(float t, float a, float cover, float burst) {
    float glimmer = .68f*std::sin(a)+.36f*std::sin(2*a-.45f)+.18f*std::sin(3*a);
    float drift = .084f*std::sin(a)+.036f*std::sin(2*a)-.22f*cover;
    float sweep = 1020 + 121*std::sin(a-.5f) + 160*cover;
    float focus = 300 + (t+2.65f)*192;
    for (int j = 0; j < rows; ++j) {
        float y = j*step/scale;
        for (int i = 0; i < cols; ++i) {
            float x = i*step/scale;
            float beam = shafts(x,y,drift);
            float window = bell((x-1093)/316)*bell(y/390);
            float floor = bell((x-1045)/123)*fade(569,749,y);
            float metal = bell((x-921)/145)*bell((y-356)/180)
                        + bell((x-1162)/106)*bell((y-74)/38);
            float ray = bell((x+.38f*y-sweep)/115);
            float silver = (.52f*burst*bell((y-focus)/66) + .26f*ray)*metal;
            float moon = .16f*glimmer*(1-cover)+.32f*burst;
            float gain = 1 - cover*(.28f+.43f*window+.23f*floor)
                       + moon*(.17f+.74f*window+.73f*floor+.29f*metal);
            float rays = beam*(8 + 5*glimmer + 13*burst)*(1-cover);
            field[j][i] = {gain,rays,silver};
        }
    }
    for (int y = 0; y < height; ++y) {
        float v = float(y%step)/step;
        auto at = [&](int i) {
            Light l = field[y/step][i], r = field[y/step+1][i];
            return Light{l.gain+(r.gain-l.gain)*v, l.rays+(r.rays-l.rays)*v,
                         l.specular+(r.specular-l.specular)*v};
        };
        Light l = at(0);
        for (int x = 0; x < width; x += step) {
            Light r = at(x/step+1);
            for (int k = 0; k < step; ++k) {
                int n = y*width+x+k;
                float u = float(k)/step;
                RGB p = plate[n];
                float spec = (l.specular+(r.specular-l.specular)*u)*fade(69,168,p.g);
                float gain = l.gain+(r.gain-l.gain)*u+spec;
                float rays = (l.rays+(r.rays-l.rays)*u)*fade(14,60,p.g);
                frame[n] = rgb(color(p)*gain + Vec{.97f,.99f,1.f}*rays);
            }
            l = r;
        }
    }
}

struct Mote { float x, y, start, depth, speed, glow, phase; };
std::vector<Mote> motes;
void setup() {
    clearSilk();
    std::mt19937 rng(41127);
    auto random = [&](float a, float b) { return a+(b-a)*(rng()/4294967296.f); };
    for (int i = 0; i < 1360; ++i) {
        motes.push_back({random(228,1850), random(-145,880), random(0,period),
                         random(.6f,4.8f), random(30,101), random(36,151), random(0,tau)});
    }
}

void dust(float seconds, float light) {
    for (const auto& m : motes) {
        float t = seconds - m.start;
        if (t < 0) t += period;
        float wave = m.phase+t*1.65f;
        float x = m.x - (m.speed*t + 16*std::sin(wave))/m.depth;
        float y = m.y + (24*t + 22*std::sin(wave+.009f*x)+10*std::sin(3*t))/m.depth;
        if (x < 0 || x >= 1600 || y < 0 || y >= 900) continue;
        const Light& illumination = field[int(y*scale/step)][int(x*scale/step)];
        float intensity = (.18f+.36f*bell((x-960)/407)+.036f*illumination.rays)*light;
        intensity *= (.47f+.53f*sq(std::sin(m.phase+2*t)))*fade(0,1,t)*fade(period,6,t);
        float blur = fade(1.43f,.62f,m.depth);
        float radius = .66f+1.73f/m.depth + 1.48f*blur;
        float shine = intensity*m.glow*(1-.58f*blur);
        if (shine < 1) continue;
        int left = std::max(0,int(x*scale-2*radius)), right = std::min(width-1,int(x*scale+2*radius));
        int top = std::max(0,int(y*scale-2*radius)), bottom = std::min(height-1,int(y*scale+2*radius));
        for (int j = top; j <= bottom; ++j) for (int i = left; i <= right; ++i) {
            float amount = shine*std::exp(-(sq(i-x*scale)+sq(j-y*scale))/sq(radius));
            RGB& p = frame[j*width+i];
            p = rgb(color(p)+Vec{1,.966f,.9f}*amount);
        }
    }
}

// A cupped rose petal. Pitch changes which side catches the window light.
// The central crease, curled edges and wider outer lobe rotate as one surface.
void petal(float x, float y, float size, float pitch, float roll, float light, float opacity) {
    constexpr int n = 12;
    float cp = std::cos(pitch), sp = std::sin(pitch);
    float cr = std::cos(roll), sr = std::sin(roll);
    Vec axis{cr,sr,0}, side{-sr*sp,cr*sp,cp}, up{-sr*cp,cr*cp,-sp};
    std::vector<Vertex> mesh;
    mesh.reserve((n+1)*(n+1));
    for (int i = 0; i <= n; ++i) {
        float u = 2.f*i/n-1;
        float width = std::sqrt(std::max(0.f,1-u*u))*(.76f+.25f*u);
        for (int j = 0; j <= n; ++j) {
            float v = (2.f*j/n-1)*width;
            float curl = .37f*u*u+.45f*v*v+.27f*u*v;
            Vec p = axis*u + side*v - up*curl;
            Vec normal = unit(up + axis*(.74f*u+.27f*v) + side*(.9f*v+.27f*u));
            float glow = std::abs(dot(normal,{.29f,-.85f,.42f}));
            float edge = j == 0 || j == n ? 1.f : 0;
            Vec tint = Vec{29,10,14}+Vec{66,24,27}*(glow*glow)+Vec{54,39,37}*edge;
            mesh.push_back({Vec{x,y,0}+p*size,tint*light});
        }
    }
    draw(mesh,n+1,opacity);
}

void roses(float t, float seconds, float light) {
    // Alternating lift as the petals tumble, with a steady draft to the left.
    struct Flight { float x, start, speed, fall, size, spin; };
    constexpr Flight flights[] = {
        {609,  2.9f, 62,136, 5, 3.7f}, {1592, 5.6f, 53,148, 7, 3.1f},
        {963,   .6f, 99,158, 9, 2.7f}, {1042, 5.3f, 76,173,10, 3.5f},
        {480,  7.2f,127,211,14, 2.3f}, {1715, 1.4f,101,195,13, 2.9f}
    };
    for (const auto& f : flights) {
        float age = seconds-f.start;
        if (age < 0) age += period;
        float spin = age*f.spin+f.start;
        float x = f.x - f.speed*age + 32*std::sin(spin*.82f) + 8*std::sin(spin*1.7f);
        float y = -38 + f.fall*age + 13*std::cos(spin*1.14f);
        if (x < -23 || x > 1623 || y < -23 || y > 923) continue;
        float roll = .43f*std::sin(spin+.73f)+.78f*std::cos(.64f*spin);
        float lit = .58f+.38f*bell((x-944)/343)+.16f*std::cos(spin+.3f);
        petal(x,y,f.size,spin,roll,light*lit,.94f);
    }
    if (t >= -.82f) return;

    // The intro finishes on the painted petal below the princess. Until it
    // lands, continue the wet flagstone and draw its approaching shadow.
    float flight = std::min(0.f, t+1.08f);
    float approach = fade(-1.8f,0,flight);
    float x = 1087.5f - 102*flight + 34*std::sin(3.6f*flight)*(1-approach);
    float y = 830 + 203*flight + 13*std::sin(4.75f*flight)*(1-approach);
    float opacity = 1-fade(-1.08f,-.82f,t);
    for (int j = 1306; j <= 1355; ++j) for (int i = 1706; i <= 1775; ++i) {
        float mask = fade(1.18f,.69f,std::max(std::abs(i-1740)/30.f,std::abs(j-1331)/20.f));
        float shadow = bell((i-x*scale)/22)*bell((j-1337)/5)*bell(flight/.19f);
        RGB& p = frame[j*width+i];
        Vec stone = color(frame[j*width+i-72])*(1-.57f*shadow);
        p = rgb(color(p)*(1-opacity*mask)+stone*(opacity*mask));
    }
    petal(x,y,15, .24f + 3.1f*flight, .85f*std::sin(3.45f*flight),
          light*(1-.21f*approach),opacity);
}

} // namespace

int main(int argc, char** argv) {
    return render(argc, argv, setup, [](float t, float seconds) {
        float a = tau*seconds/period;
        float cover = 1-fade(-5.1f,-2.7f,t);
        float burst = fade(-4,-2.7f,t)*(1-fade(-2.7f,-.35f,t));
        float light = 1-.43f*cover+.12f*burst+.07f*std::sin(a);
        Draft wind{a, cover, burst};
        chapel(t,a,cover,burst);
        ribbon(wind,true,light);
        ribbon(wind,false,light);
        dust(seconds,light);
        roses(t,seconds,light);
    });
}
