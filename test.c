/* Windows console animation. Build: gcc test.c -o fireworks.exe -lm */
#include <windows.h>
#include <conio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define WIDTH_LIMIT 160
#define HEIGHT_LIMIT 60
#define COUNT 8
#define SPARKS 80
#define PI 3.14159265358979323846

typedef struct {
    double x, y, vx, vy, life;
} Particle;

typedef struct {
    int state; /* 0: waiting, 1: ascending, 2: exploding */
    double x, y, vx, vy, delay;
    WORD color;
    Particle particles[SPARKS];
} Firework;

static CHAR_INFO frame[WIDTH_LIMIT * HEIGHT_LIMIT];
static Firework fireworks[COUNT];
static int width, height;
static volatile LONG running = 1;

static BOOL WINAPI stop_animation(DWORD event)
{
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
        InterlockedExchange(&running, 0);
        return TRUE;
    }
    return FALSE;
}

static double random_between(double low, double high)
{
    return low + (high - low) * (double)rand() / RAND_MAX;
}

static void draw(double x, double y, char ch, WORD color)
{
    int column = (int)floor(x + 0.5), row = (int)floor(y + 0.5);
    if (column >= 0 && column < width && row >= 1 && row < height) {
        frame[row * width + column].Char.AsciiChar = ch;
        frame[row * width + column].Attributes = color;
    }
}

static void update(Firework *f, double dt)
{
    int i, alive = 0;
    if (f->state == 0) {
        f->delay -= dt;
        if (f->delay > 0) return;
        f->state = 1;
        f->x = random_between(width * 0.15, width * 0.85);
        f->y = height - 1;
        f->vx = random_between(-2, 2);
        f->vy = -sqrt(20 * height * random_between(0.5, 0.8));
        f->color = (WORD)(1 + rand() % 7);
    }
    if (f->state == 1) {
        f->x += f->vx * dt;
        f->y += f->vy * dt;
        f->vy += 10 * dt;
        draw(f->x, f->y + 2, '.', f->color);
        draw(f->x, f->y + 1, '|', f->color);
        draw(f->x, f->y, '*', f->color | FOREGROUND_INTENSITY);
        if (f->vy < -2) return;
        f->state = 2;
        for (i = 0; i < SPARKS; ++i) {
            Particle *p = &f->particles[i];
            double angle = random_between(0, 2 * PI);
            double speed = random_between(2, height * 0.24);
            p->x = f->x;
            p->y = f->y;
            /* Double horizontal speed to account for character shape. */
            p->vx = 2 * cos(angle) * speed;
            p->vy = sin(angle) * speed;
            p->life = random_between(0.8, 2.1);
        }
    }
    for (i = 0; i < SPARKS; ++i) {
        Particle *p = &f->particles[i];
        WORD color = f->color;
        p->life -= dt;
        if (p->life <= 0) continue;
        alive = 1;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 4 * dt;
        p->vx *= exp(-0.7 * dt);
        if (p->life > 0.6) color |= FOREGROUND_INTENSITY;
        draw(p->x, p->y, p->life > 0.6 ? '*' : '.', color);
    }
    if (!alive) {
        f->state = 0;
        f->delay = random_between(0.2, 1.2);
    }
}

int main(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    CONSOLE_CURSOR_INFO saved_cursor, hidden_cursor;
    LARGE_INTEGER frequency, previous, now;
    COORD origin = {0, 0};
    const char *title = " FIREWORKS | Press Q or Esc to exit ";
    int i, result = 0;

    if (!GetConsoleScreenBufferInfo(output, &info) ||
        !GetConsoleCursorInfo(output, &saved_cursor)) {
        fprintf(stderr, "Please run this program in a Windows terminal.\n");
        return 1;
    }
    hidden_cursor = saved_cursor;
    hidden_cursor.bVisible = FALSE;
    SetConsoleCursorInfo(output, &hidden_cursor);
    SetConsoleCtrlHandler(stop_animation, TRUE);
    srand((unsigned int)time(NULL));
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&previous);
    for (i = 0; i < COUNT; ++i) fireworks[i].delay = i * 0.4;

    while (InterlockedCompareExchange(&running, 1, 1)) {
        SMALL_RECT area;
        COORD size;
        double dt;
        while (_kbhit()) {
            int key = _getch();
            if (key == 0 || key == 224) (void)_getch();
            else if (key == 'q' || key == 'Q' || key == 27)
                InterlockedExchange(&running, 0);
        }
        if (!GetConsoleScreenBufferInfo(output, &info)) {
            result = 1;
            break;
        }
        width = info.srWindow.Right - info.srWindow.Left + 1;
        height = info.srWindow.Bottom - info.srWindow.Top + 1;
        if (width > WIDTH_LIMIT) width = WIDTH_LIMIT;
        if (height > HEIGHT_LIMIT) height = HEIGHT_LIMIT;
        QueryPerformanceCounter(&now);
        dt = (double)(now.QuadPart - previous.QuadPart) / frequency.QuadPart;
        previous = now;
        if (dt > 0.05) dt = 0.05;
        for (i = 0; i < width * height; ++i) {
            frame[i].Char.AsciiChar = ' ';
            frame[i].Attributes = 0;
        }
        for (i = 0; title[i] && i < width; ++i) {
            frame[i].Char.AsciiChar = title[i];
            frame[i].Attributes = 15;
        }
        for (i = 0; i < COUNT; ++i) update(&fireworks[i], dt);
        size.X = (SHORT)width;
        size.Y = (SHORT)height;
        area = info.srWindow;
        area.Right = (SHORT)(area.Left + width - 1);
        area.Bottom = (SHORT)(area.Top + height - 1);
        if (!WriteConsoleOutputA(output, frame, size, origin, &area)) {
            result = 1;
            break;
        }
        Sleep(25);
    }
    SetConsoleCursorInfo(output, &saved_cursor);
    SetConsoleCursorPosition(output, info.dwCursorPosition);
    SetConsoleCtrlHandler(stop_animation, FALSE);
    return result;
}
