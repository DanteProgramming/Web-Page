/*
 * Terminal black hole simulation
 *
 * Compile: gcc -O2 -std=c11 BlackHole.c -o BlackHole -lm
 * Run:     .\BlackHole
 *
 * This is a visual approximation. It shows gravitational lensing,
 * an accretion disk, a photon ring, and animated infalling matter.
 */
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#else
#include <unistd.h>
#include <sys/ioctl.h>
#include <time.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <signal.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_WIDTH 160
#define MAX_HEIGHT 60

static volatile sig_atomic_t running = 1;

static void on_sigint(int signal_number)
{
    (void)signal_number;
    running = 0;
}

static void sleep_ms(int milliseconds)
{
#ifdef _WIN32
    Sleep(milliseconds);
#else
    usleep(milliseconds * 1000);
#endif
}

static void term_size(int *width, int *height)
{
    *width = 100;
    *height = 36;

#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        int columns = info.srWindow.Right - info.srWindow.Left + 1;
        int rows = info.srWindow.Bottom - info.srWindow.Top + 1;
        if (columns >= 40) *width = columns;
        if (rows >= 20) *height = rows;
    }
#else
    struct winsize size;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 &&
        size.ws_col > 0 && size.ws_row > 0) {
        *width = size.ws_col;
        *height = size.ws_row;
    }
#endif

    if (*width > MAX_WIDTH) *width = MAX_WIDTH;
    if (*height > MAX_HEIGHT) *height = MAX_HEIGHT;
}

static unsigned int hash_2d(int x, int y)
{
    unsigned int value = (unsigned int)x * 374761393u;
    value ^= (unsigned int)y * 668265263u;
    value = (value ^ (value >> 13)) * 1274126177u;
    return value ^ (value >> 16);
}

static float noise_2d(int x, int y)
{
    return (hash_2d(x, y) & 1023u) / 1023.0f;
}

static float clamp01(float value)
{
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

static void set_rgb(char *character, unsigned char color[3],
                    char ch, unsigned char r, unsigned char g, unsigned char b)
{
    *character = ch;
    color[0] = r;
    color[1] = g;
    color[2] = b;
}

int main(void)
{
    signal(SIGINT, on_sigint);

    int width;
    int height;
    term_size(&width, &height);
    if (width < 40) width = 40;
    if (height < 20) height = 20;

    char screen[MAX_HEIGHT * MAX_WIDTH];
    unsigned char colors[MAX_HEIGHT * MAX_WIDTH][3];
    float time_value = 0.0f;

    printf("\x1b[?25l");
    printf("\x1b[2J");

    while (running) {
        memset(screen, ' ', sizeof(screen));
        memset(colors, 0, sizeof(colors));

        float center_x = (float)width * 0.5f;
        float center_y = (float)height * 0.50f;
        float scale = (float)height * 0.5f;

        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int index = y * MAX_WIDTH + x;
                float sx = ((float)x - center_x) / (scale * 0.52f);
                float sy = ((float)y - center_y) / scale;
                float r = sqrtf(sx * sx + sy * sy);
                float angle = atan2f(sy, sx);

                /* Lensed deep-sky background. */
                float source_x = sx;
                float source_y = sy;
                if (r > 0.12f) {
                    float deflection = 0.030f / (r * r + 0.015f);
                    deflection = fminf(deflection, 0.25f);
                    source_x -= sx * deflection;
                    source_y -= sy * deflection;
                }

                int cell_x = (int)floorf(source_x * 24.0f);
                int cell_y = (int)floorf(source_y * 24.0f);
                float star_noise = noise_2d(cell_x, cell_y);
                float star_seed = noise_2d(cell_x + 91, cell_y - 47);
                char star = ' ';

                if (star_noise > 0.985f) star = '.';
                if (star_noise > 0.995f) star = '*';
                if (star_noise > 0.9985f) star = '+';

                float twinkle = 0.60f + 0.40f * sinf(time_value * 2.0f +
                                  star_seed * 20.0f);
                if (star != ' ') {
                    set_rgb(&screen[index], colors[index], star,
                            (unsigned char)(120.0f * twinkle),
                            (unsigned char)(145.0f * twinkle),
                            (unsigned char)(255.0f * twinkle));
                }

                /* Bright Einstein ring produced by strong lensing. */
                float ring_distance = fabsf(r - 0.205f);
                if (ring_distance < 0.012f) {
                    float pulse = 0.65f + 0.35f * sinf(time_value * 3.0f +
                                  angle * 5.0f);
                    set_rgb(&screen[index], colors[index],
                            pulse > 0.86f ? '@' : '*',
                            (unsigned char)(220.0f * pulse),
                            (unsigned char)(240.0f * pulse),
                            255);
                }

                /* A broad, tilted accretion disk. */
                float tilt = 0.105f;
                float disk_x = sx;
                float disk_y = sy - tilt * sx;
                float disk_radius = sqrtf(disk_x * disk_x +
                                          (disk_y / 0.20f) * (disk_y / 0.20f));
                float disk_y_abs = fabsf(disk_y);
                float disk_band = fabsf(disk_y_abs - 0.035f);

                if (r > 0.155f && disk_radius < 1.18f &&
                    disk_y_abs < 0.17f + 0.03f * fabsf(disk_x)) {
                    float radial = clamp01((disk_radius - 0.19f) / 0.99f);
                    float inner = 1.0f - clamp01(radial);
                    float turbulence = 0.50f +
                                      0.50f * sinf(disk_radius * 38.0f -
                                                   angle * 9.0f - time_value * 4.0f);
                    float streak = 0.50f +
                                   0.50f * sinf(disk_radius * 75.0f +
                                                angle * 16.0f + time_value * 7.0f);
                    float intensity = inner * 0.72f +
                                      (1.0f - fabsf(disk_band) * 8.0f) * 0.18f +
                                      turbulence * 0.14f + streak * 0.08f;
                    intensity = clamp01(intensity);

                    if (intensity > 0.16f) {
                        char disk_char = ' ';
                        if (intensity > 0.22f) disk_char = '.';
                        if (intensity > 0.40f) disk_char = ':';
                        if (intensity > 0.58f) disk_char = '=';
                        if (intensity > 0.72f) disk_char = '#';
                        if (intensity > 0.88f) disk_char = '@';

                        unsigned char red = (unsigned char)(255.0f);
                        unsigned char green = (unsigned char)(70.0f +
                                                         170.0f * intensity);
                        unsigned char blue = (unsigned char)(20.0f +
                                                         75.0f * intensity);

                        /* Doppler shift: approaching side is bluer,
                           receding side is redder. */
                        if (sx > 0.0f) {
                            blue = (unsigned char)fminf(255.0f, blue + 90.0f);
                        } else {
                            red = (unsigned char)fminf(255.0f, red + 30.0f);
                        }

                        set_rgb(&screen[index], colors[index], disk_char,
                                red, green, blue);
                    }
                }

                /* Top and bottom lensed disk arcs. */
                float lens_arc = fabsf(r - (0.24f + 0.055f *
                                  cosf(angle * 2.0f)));
                if (lens_arc < 0.012f && fabsf(sy) > 0.10f) {
                    set_rgb(&screen[index], colors[index],
                            '@', 255, 180, 80);
                }

                /* Event horizon: no light escapes. */
                if (r < 0.145f) {
                    set_rgb(&screen[index], colors[index], ' ',
                            0, 0, 0);
                }
            }
        }

        printf("\x1b[H");
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int index = y * MAX_WIDTH + x;
                printf("\x1b[38;2;%u;%u;%um%c",
                       (unsigned)colors[index][0],
                       (unsigned)colors[index][1],
                       (unsigned)colors[index][2],
                       screen[index]);
            }
            putchar('\n');
        }
        fflush(stdout);

        time_value += 0.045f;
        sleep_ms(40);
    }

    printf("\x1b[0m\x1b[2J\x1b[H\x1b[?25h");
    fflush(stdout);
    return 0;
}
