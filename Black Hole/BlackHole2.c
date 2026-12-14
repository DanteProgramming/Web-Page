#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <signal.h>
#include <string.h>

#ifdef _OPENMP
#include <omp.h>
#endif

#ifdef _WIN32
#include <windows.h>
#define SLEEP_MS(ms) Sleep(ms)
#else
#include <unistd.h>
#define SLEEP_MS(ms) usleep((ms) * 1000)
#endif

// Terminal grid size (each row uses top/bottom half-blocks -> 2x vertical pixels)
#define COLS 120
#define ROWS 44

// Heavy compute settings: supersampling & RK4 relativistic ray integration
#define AA_SAMPLES 4        // 4x4 = 16 rays per sub-pixel
#define MAX_STEPS 420
#define BASE_DT 0.035

// Black hole & accretion disk parameters (in units of Schwarzschild radius Rs = 1.0)
#define RS 1.0
#define DISK_INNER 2.2
#define DISK_OUTER 9.5
#define ESCAPE_R 28.0

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static volatile int keep_running = 1;

void handle_sigint(int sig) {
    (void)sig;
    keep_running = 0;
}

typedef struct {
    double x, y, z;
} Vec3;

typedef struct {
    double r, g, b; // Linear-ish RGB in [0, 1+]
} RGB;

static inline Vec3 v3(double x, double y, double z) { return (Vec3){x, y, z}; }
static inline Vec3 v_add(Vec3 a, Vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vec3 v_sub(Vec3 a, Vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vec3 v_mul(Vec3 a, double s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline double v_dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline double v_len2(Vec3 a) { return v_dot(a, a); }
static inline double v_len(Vec3 a) { return sqrt(v_len2(a)); }
static inline Vec3 v_norm(Vec3 a) {
    double l = v_len(a);
    return l > 1e-12 ? v_mul(a, 1.0 / l) : v3(0.0, 0.0, 0.0);
}
static inline Vec3 v_cross(Vec3 a, Vec3 b) {
    return v3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

static inline double clamp01(double x) {
    if (x < 0.0) return 0.0;
    if (x > 1.0) return 1.0;
    return x;
}

static inline double smoothstep(double edge0, double edge1, double x) {
    double t = clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.0 - 2.0 * t);
}

// Deterministic hash & smooth 2D noise for accretion disk filaments and stars
static inline double hash21(double x, double y) {
    double h = sin(x * 127.1 + y * 311.7) * 43758.5453123;
    return h - floor(h);
}

static double noise2D(double x, double y) {
    double ix = floor(x);
    double iy = floor(y);
    double fx = x - ix;
    double fy = y - iy;

    double ux = fx * fx * (3.0 - 2.0 * fx);
    double uy = fy * fy * (3.0 - 2.0 * fy);

    double a = hash21(ix, iy);
    double b = hash21(ix + 1.0, iy);
    double c = hash21(ix, iy + 1.0);
    double d = hash21(ix + 1.0, iy + 1.0);

    return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy;
}

static double fbm2D(double x, double y, int octaves) {
    double value = 0.0;
    double amp = 0.5;
    double freq = 1.0;
    for (int i = 0; i < octaves; i++) {
        value += amp * noise2D(x * freq, y * freq);
        freq *= 2.07;
        amp *= 0.5;
    }
    return value;
}

// Photon acceleration in Schwarzschild metric (G = c = 1, Rs = 2M = 1.0 => M = 0.5):
// Exact null geodesic acceleration in Cartesian coordinates:
// d^2 x / d lambda^2 = - (3/2) * Rs * |L|^2 * x / r^5
// where L = x x v is the conserved orbital angular momentum vector.
static inline Vec3 geodesic_accel(Vec3 pos, Vec3 vel) {
    double r2 = v_len2(pos);
    double r = sqrt(r2);
    if (r < 1e-4) return v3(0.0, 0.0, 0.0);
    Vec3 L = v_cross(pos, vel);
    double L2 = v_len2(L);
    double r5 = r2 * r2 * r;
    double factor = -1.5 * RS * L2 / r5;
    return v_mul(pos, factor);
}

// Single RK4 integration step for position `pos` and unit/tangent velocity `vel`
static void rk4_step(Vec3 *pos, Vec3 *vel, double dt) {
    Vec3 p0 = *pos;
    Vec3 v0 = *vel;

    Vec3 k1_p = v0;
    Vec3 k1_v = geodesic_accel(p0, v0);

    Vec3 p2 = v_add(p0, v_mul(k1_p, 0.5 * dt));
    Vec3 v2 = v_add(v0, v_mul(k1_v, 0.5 * dt));
    Vec3 k2_p = v2;
    Vec3 k2_v = geodesic_accel(p2, v2);

    Vec3 p3 = v_add(p0, v_mul(k2_p, 0.5 * dt));
    Vec3 v3 = v_add(v0, v_mul(k2_v, 0.5 * dt));
    Vec3 k3_p = v3;
    Vec3 k3_v = geodesic_accel(p3, v3);

    Vec3 p4 = v_add(p0, v_mul(k3_p, dt));
    Vec3 v4 = v_add(v0, v_mul(k3_v, dt));
    Vec3 k4_p = v4;
    Vec3 k4_v = geodesic_accel(p4, v4);

    *pos = v_add(p0, v_mul(v_add(v_add(k1_p, v_mul(k2_p, 2.0)), v_add(v_mul(k3_p, 2.0), k4_p)), dt / 6.0));
    *vel = v_add(v0, v_mul(v_add(v_add(k1_v, v_mul(k2_v, 2.0)), v_add(v_mul(k3_v, 2.0), k4_v)), dt / 6.0));
}

// Blackbody-inspired color mapping from temperature/intensity
static RGB blackbody_color(double temp, double intensity) {
    temp = clamp01(temp);
    double r, g, b;

    if (temp < 0.35) {
        double t = temp / 0.35;
        r = 0.45 + 0.55 * t;
        g = 0.06 + 0.24 * t * t;
        b = 0.02 + 0.04 * t;
    } else if (temp < 0.72) {
        double t = (temp - 0.35) / 0.37;
        r = 1.0;
        g = 0.30 + 0.58 * t;
        b = 0.06 + 0.34 * t * t;
    } else {
        double t = (temp - 0.72) / 0.28;
        r = 1.0;
        g = 0.88 + 0.12 * t;
        b = 0.40 + 0.60 * t;
    }

    return (RGB){r * intensity, g * intensity, b * intensity};
}

// Background starfield when a photon escapes to infinity
static RGB sample_starfield(Vec3 dir) {
    Vec3 d = v_norm(dir);
    double theta = atan2(d.z, d.x);
    double phi = asin(clamp01(d.y * 0.5 + 0.5) * 2.0 - 1.0);

    // Coarse & fine star grids
    double gx = floor(theta * 55.0);
    double gy = floor(phi * 55.0);
    double h = hash21(gx, gy);

    double star = 0.0;
    if (h > 0.986) {
        double cx = (theta * 55.0) - gx - 0.5;
        double cy = (phi * 55.0) - gy - 0.5;
        double dist2 = cx * cx + cy * cy;
        star = exp(-dist2 * 28.0) * ((h - 0.986) / 0.014);
    }

    // Subtle galactic dust/glow band
    double band = exp(-pow((d.y + 0.25 * sin(theta)) * 4.5, 2.0));
    double nebula = fbm2D(theta * 3.0 + 10.0, phi * 3.0 + 10.0, 4) * band * 0.08;

    RGB col = {
        star * 1.1 + nebula * 0.8,
        star * 1.05 + nebula * 0.7,
        star * 1.25 + nebula * 1.1
    };
    return col;
}

// Trace a single light ray through curved spacetime
static RGB trace_ray(Vec3 start_pos, Vec3 start_dir, double sim_time) {
    Vec3 pos = start_pos;
    Vec3 vel = v_norm(start_dir);

    RGB accum = {0.0, 0.0, 0.0};
    double transmittance = 1.0;
    double min_r_seen = 1e9;

    for (int step = 0; step < MAX_STEPS; step++) {
        double r = v_len(pos);
        if (r < min_r_seen) min_r_seen = r;

        // Absorbed by event horizon
        if (r <= RS * 1.01) {
            break;
        }

        // Escaped to deep space
        if (r > ESCAPE_R) {
            RGB stars = sample_starfield(vel);
            accum.r += transmittance * stars.r;
            accum.g += transmittance * stars.g;
            accum.b += transmittance * stars.b;
            break;
        }

        // Adapt step size near photon sphere / disk for higher accuracy
        double dt = BASE_DT;
        if (r < 3.5) dt *= 0.5;
        if (r < 1.8) dt *= 0.5;

        Vec3 prev_pos = pos;
        rk4_step(&pos, &vel, dt);

        // Soft volumetric / planar accretion disk intersection around y = 0
        if ((prev_pos.y > 0.0 && pos.y <= 0.0) || (prev_pos.y < 0.0 && pos.y >= 0.0)) {
            double denom = prev_pos.y - pos.y;
            double t = (fabs(denom) > 1e-12) ? (prev_pos.y / denom) : 0.0;
            double hx = prev_pos.x + t * (pos.x - prev_pos.x);
            double hz = prev_pos.z + t * (pos.z - prev_pos.z);
            double hr = sqrt(hx * hx + hz * hz);

            if (hr >= DISK_INNER && hr <= DISK_OUTER) {
                double phi = atan2(hz, hx);
                // Keplerian angular velocity increases closer to the black hole
                double omega = 2.4 / pow(hr, 1.35);
                double spiral_angle = phi + sim_time * omega - 3.2 * log(hr);

                // Multi-octave swirling plasma streaks
                double turb1 = fbm2D(cos(spiral_angle) * 2.5 + hr * 1.4, sin(spiral_angle) * 2.5 - sim_time * 0.4, 5);
                double rings = 0.5 + 0.5 * sin(hr * 7.5 - sim_time * 1.8 + turb1 * 4.5);
                double filament = clamp01(0.35 + 0.75 * turb1) * (0.55 + 0.45 * rings);

                // Radial profile: hot near ISCO/inner edge, tapering smoothly outward
                double inner_fade = smoothstep(DISK_INNER, DISK_INNER + 0.65, hr);
                double outer_fade = 1.0 - smoothstep(DISK_INNER + 1.2, DISK_OUTER, hr);
                double radial = inner_fade * pow(outer_fade, 1.6);

                // Orbital tangent direction (counter-clockwise in XZ plane)
                Vec3 tangent = v_norm(v3(-hz, 0.0, hx));
                Vec3 to_cam = v_norm(v_sub(start_pos, v3(hx, 0.0, hz)));

                // Relativistic orbital speed v ~ sqrt(GM / r)
                double beta = clamp01(0.55 * sqrt(DISK_INNER / hr));
                double cos_theta = v_dot(tangent, to_cam);
                double gamma = 1.0 / sqrt(1.0 - beta * beta);
                // Doppler factor D = 1 / (gamma * (1 - beta * cos(theta)))
                double doppler = 1.0 / (gamma * (1.0 - beta * cos_theta));
                double beaming = pow(clamp01(doppler * 0.85), 2.4);

                // Gravitational redshift near horizon
                double grav_redshift = sqrt(fmax(0.05, 1.0 - RS / hr));

                // Higher-order lensed rays (passing behind/around photon sphere) are slightly fainter
                double temp = clamp01(radial * (0.45 + 0.65 * filament) * pow(doppler, 0.65) * grav_redshift);
                double disk_opacity = clamp01(radial * filament * 0.88);
                double emission = radial * filament * beaming * grav_redshift * 1.9;

                RGB dcol = blackbody_color(temp, emission);
                accum.r += transmittance * dcol.r;
                accum.g += transmittance * dcol.g;
                accum.b += transmittance * dcol.b;

                transmittance *= (1.0 - disk_opacity);
                if (transmittance < 0.01) break;
            }
        }
    }

    // Subtle photon-sphere / grazing glow for rays that graze near r ~ 1.5 Rs
    double ring_dist = fabs(min_r_seen - 1.5 * RS);
    if (ring_dist < 0.14 && transmittance > 0.05) {
        double glow = exp(-ring_dist * ring_dist / (2.0 * 0.04 * 0.04)) * 0.28;
        RGB gcol = blackbody_color(0.85, glow);
        accum.r += transmittance * gcol.r;
        accum.g += transmittance * gcol.g;
        accum.b += transmittance * gcol.b;
    }

    return accum;
}

static void enable_terminal_features(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hOut, &mode)) {
            mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, mode);
        }
    }
#endif
}

int main(void) {
    signal(SIGINT, handle_sigint);
    enable_terminal_features();

    // Hide cursor and clear screen
    printf("\x1b[?25l\x1b[2J");
    fflush(stdout);

    // Camera tilted slightly above the equatorial plane
    double cam_dist = 13.5;
    double cam_elev = 0.22; // radians (~12.6 degrees above plane)
    Vec3 cam_pos = v3(0.0, sin(cam_elev) * cam_dist, -cos(cam_elev) * cam_dist);
    Vec3 target = v3(0.0, -0.15, 0.0);
    Vec3 forward = v_norm(v_sub(target, cam_pos));
    Vec3 world_up = v3(0.0, 1.0, 0.0);
    Vec3 right = v_norm(v_cross(forward, world_up));
    Vec3 up = v_cross(right, forward);

    // Each terminal cell represents two vertical pixels (top & bottom half-block)
    int img_w = COLS;
    int img_h = ROWS * 2;
    double aspect = (double)img_w / (double)img_h;
    double fov_scale = 0.62;

    RGB *frame = (RGB *)malloc((size_t)img_w * (size_t)img_h * sizeof(RGB));
    if (!frame) {
        fprintf(stderr, "Failed to allocate frame buffer.\n");
        return 1;
    }

    // Large output buffer for smooth, non-flickering terminal draws
    size_t out_cap = (size_t)COLS * (size_t)ROWS * 48 + 4096;
    char *out_buf = (char *)malloc(out_cap);
    if (!out_buf) {
        free(frame);
        fprintf(stderr, "Failed to allocate output buffer.\n");
        return 1;
    }

    double sim_time = 0.0;

    while (keep_running) {
        #pragma omp parallel for schedule(dynamic, 1) if(img_h > 16)
        for (int py = 0; py < img_h; py++) {
            for (int px = 0; px < img_w; px++) {
                RGB sum = {0.0, 0.0, 0.0};

                for (int sy = 0; sy < AA_SAMPLES; sy++) {
                    for (int sx = 0; sx < AA_SAMPLES; sx++) {
                        // Stratified sub-pixel jitter
                        double jx = (sx + 0.5 + (hash21(px * 13.0 + sx, py * 17.0 + sy + sim_time) - 0.5) * 0.4) / AA_SAMPLES;
                        double jy = (sy + 0.5 + (hash21(px * 29.0 + sy, py * 31.0 + sx - sim_time) - 0.5) * 0.4) / AA_SAMPLES;

                        double u = (2.0 * ((px + jx) / img_w) - 1.0) * aspect * fov_scale;
                        double v = (1.0 - 2.0 * ((py + jy) / img_h)) * fov_scale;

                        Vec3 ray_dir = v_norm(v_add(forward, v_add(v_mul(right, u), v_mul(up, v))));
                        RGB sample = trace_ray(cam_pos, ray_dir, sim_time);

                        sum.r += sample.r;
                        sum.g += sample.g;
                        sum.b += sample.b;
                    }
                }

                double inv_n = 1.0 / (AA_SAMPLES * AA_SAMPLES);
                // Reinhard-like tone mapping + gamma correction
                double r = pow(clamp01((sum.r * inv_n) / (1.0 + sum.r * inv_n * 0.75)), 1.0 / 2.2);
                double g = pow(clamp01((sum.g * inv_n) / (1.0 + sum.g * inv_n * 0.75)), 1.0 / 2.2);
                double b = pow(clamp01((sum.b * inv_n) / (1.0 + sum.b * inv_n * 0.75)), 1.0 / 2.2);

                frame[py * img_w + px] = (RGB){r, g, b};
            }
        }

        // Compose Unicode upper half-block '▀' frame (top pixel = fg, bottom pixel = bg)
        size_t pos_out = 0;
        pos_out += (size_t)snprintf(out_buf + pos_out, out_cap - pos_out, "\x1b[H");

        for (int row = 0; row < ROWS; row++) {
            int top_y = row * 2;
            int bot_y = row * 2 + 1;

            for (int col = 0; col < COLS; col++) {
                RGB top = frame[top_y * img_w + col];
                RGB bot = frame[bot_y * img_w + col];

                int tr = (int)(clamp01(top.r) * 255.0 + 0.5);
                int tg = (int)(clamp01(top.g) * 255.0 + 0.5);
                int tb = (int)(clamp01(top.b) * 255.0 + 0.5);

                int br = (int)(clamp01(bot.r) * 255.0 + 0.5);
                int bg = (int)(clamp01(bot.g) * 255.0 + 0.5);
                int bb = (int)(clamp01(bot.b) * 255.0 + 0.5);

                pos_out += (size_t)snprintf(
                    out_buf + pos_out,
                    out_cap - pos_out,
                    "\x1b[38;2;%d;%d;%dm\x1b[48;2;%d;%d;%dm\xE2\x96\x80",
                    tr, tg, tb, br, bg, bb
                );
            }
            pos_out += (size_t)snprintf(out_buf + pos_out, out_cap - pos_out, "\x1b[0m\n");
        }

        fwrite(out_buf, 1, pos_out, stdout);
        fflush(stdout);

        sim_time += 0.06;
        SLEEP_MS(15);
    }

    free(frame);
    free(out_buf);
    printf("\x1b[0m\x1b[?25h\n");
    return 0;
}