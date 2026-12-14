#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <signal.h>

#ifdef _WIN32
#include <windows.h>
#define SLEEP_MS(ms) Sleep(ms)
#else
#include <unistd.h>
#define SLEEP_MS(ms) usleep((ms) * 1000)
#endif

#define WIDTH 80
#define HEIGHT 36
#define MAX_STEPS 110
#define STEP_SIZE 0.14
#define RS 1.0          // Schwarzschild radius (event horizon)
#define DISK_INNER 1.6  // Inner edge of accretion disk
#define DISK_OUTER 5.2  // Outer edge of accretion disk

static volatile int keep_running = 1;

void handle_sigint(int sig) {
    (void)sig;
    keep_running = 0;
}

typedef struct {
    double x, y, z;
} Vec3;

static inline Vec3 vec_add(Vec3 a, Vec3 b) { return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline Vec3 vec_mul(Vec3 a, double s) { return (Vec3){a.x * s, a.y * s, a.z * s}; }
static inline double vec_len(Vec3 a) { return sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
static inline Vec3 vec_norm(Vec3 a) {
    double l = vec_len(a);
    return l > 0.0 ? vec_mul(a, 1.0 / l) : a;
}

int main(void) {
    signal(SIGINT, handle_sigint);

    // Hide cursor and clear screen
    printf("\x1b[?25l\x1b[2J");

    const char *ramp = " .:-=+*#%@";
    const int ramp_len = 10;

    // Camera positioned slightly above the equatorial plane
    Vec3 cam_pos = {0.0, 1.4, -8.5};
    Vec3 forward = vec_norm((Vec3){0.0, -1.4, 8.5});
    Vec3 right   = {1.0, 0.0, 0.0};
    Vec3 up      = vec_norm((Vec3){0.0, forward.z, -forward.y});

    double aspect = (double)WIDTH / (HEIGHT * 2.0);
    double time = 0.0;

    while (keep_running) {
        // Move cursor to top-left
        printf("\x1b[H");

        for (int py = 0; py < HEIGHT; py++) {
            for (int px = 0; px < WIDTH; px++) {
                double u = (2.0 * px / WIDTH - 1.0) * aspect;
                double v = 1.0 - 2.0 * py / HEIGHT;

                Vec3 pos = cam_pos;
                Vec3 dir = vec_norm(vec_add(
                    forward,
                    vec_add(vec_mul(right, u * 0.75), vec_mul(up, v * 0.75))
                ));

                double brightness = 0.0;

                for (int step = 0; step < MAX_STEPS; step++) {
                    double r2 = pos.x * pos.x + pos.y * pos.y + pos.z * pos.z;
                    double r = sqrt(r2);

                    // Ray fell into the event horizon
                    if (r < RS) {
                        break;
                    }
                    // Ray escaped to deep space
                    if (r > 18.0) {
                        break;
                    }

                    // Gravitational lensing: bend ray toward the origin
                    double gravity = -1.5 / (r2 * r);
                    Vec3 accel = vec_mul(pos, gravity);
                    dir = vec_norm(vec_add(dir, vec_mul(accel, STEP_SIZE)));

                    Vec3 prev = pos;
                    pos = vec_add(pos, vec_mul(dir, STEP_SIZE));

                    // Check if ray crossed the accretion disk plane (y = 0)
                    if ((prev.y > 0.0 && pos.y <= 0.0) || (prev.y < 0.0 && pos.y >= 0.0)) {
                        double t = prev.y / (prev.y - pos.y);
                        double hx = prev.x + t * (pos.x - prev.x);
                        double hz = prev.z + t * (pos.z - prev.z);
                        double hr = sqrt(hx * hx + hz * hz);

                        if (hr > DISK_INNER && hr < DISK_OUTER) {
                            double angle = atan2(hz, hx);
                            // Swirling plasma bands
                            double swirl = 0.5 + 0.5 * sin(angle * 3.0 - time * 2.2 + hr * 2.2);
                            // Soft falloff at inner and outer edges
                            double radial = 1.0 - fabs(hr - 3.1) / 2.2;
                            if (radial < 0.0) radial = 0.0;
                            // Relativistic Doppler beaming (left side brighter)
                            double doppler = 1.0 + 0.35 * (hx / hr);

                            brightness += radial * (0.45 + 0.55 * swirl) * doppler;
                        }
                    }
                }

                if (brightness <= 0.02) {
                    putchar(' ');
                } else {
                    if (brightness > 1.0) brightness = 1.0;
                    int idx = (int)(brightness * (ramp_len - 1));
                    char c = ramp[idx];

                    // Colorize based on intensity (red -> orange -> yellow -> white)
                    if (brightness > 0.80)      printf("\x1b[97m%c", c); // Bright white
                    else if (brightness > 0.55) printf("\x1b[93m%c", c); // Bright yellow
                    else if (brightness > 0.30) printf("\x1b[33m%c", c); // Orange/yellow
                    else                        printf("\x1b[31m%c", c); // Red
                }
            }
            printf("\x1b[0m\n");
        }

        fflush(stdout);
        time += 0.08;
        SLEEP_MS(40);
    }

    // Restore cursor and terminal colors
    printf("\x1b[0m\x1b[?25h\n");
    return 0;
}