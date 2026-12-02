#if !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <ncurses.h>
#include <stdio.h>
#include <time.h>

#define MAX_BULLETS 64
#define MAX_CONSECUTIVE_SHOTS 3
#define COOLDOWN_MS 3000LL
#define BULLET_STEP_MS 50LL
#define FRAME_DELAY_MS 16

/* Represents a single bullet fired by the player. */
typedef struct {
    int active; /* 1 while travelling upward, 0 when unused or off-screen */
    int x;
    int y;
} Bullet;

/*
 * Returns the current monotonic clock time in milliseconds.
 * Using a monotonic clock ensures bullet speed and the 3-second cooldown
 * stay accurate regardless of how often keys are pressed.
 */
static long long get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + (long long)(ts.tv_nsec / 1000000LL);
}

/* Places the player 5 lines above the bottom row (max_y - 1). */
static int calculate_ship_y(int max_y) {
    return (max_y >= 6) ? (max_y - 6) : 0;
}

/* Activates the first available bullet slot at (x, y). */
static void spawn_bullet(Bullet bullets[], int max_bullets, int x, int y) {
    if (y < 0) {
        return;
    }
    for (int i = 0; i < max_bullets; i++) {
        if (!bullets[i].active) {
            bullets[i].active = 1;
            bullets[i].x = x;
            bullets[i].y = y;
            return;
        }
    }
}

/* Moves every active bullet upward by 1 row and removes bullets past row 0. */
static void update_bullets(Bullet bullets[], int max_bullets, int max_x) {
    for (int i = 0; i < max_bullets; i++) {
        if (!bullets[i].active) {
            continue;
        }
        bullets[i].y--;
        if (bullets[i].y < 0 || bullets[i].x >= max_x) {
            bullets[i].active = 0;
        }
    }
}

/* Redraws bullets, the player ship, and a bottom status line. */
static void render_scene(const Bullet bullets[], int max_bullets,
                         int ship_x, int ship_y, int max_y,
                         int consecutive_shots, int on_cooldown,
                         long long remaining_cooldown_ms) {
    erase();

    for (int i = 0; i < max_bullets; i++) {
        if (bullets[i].active) {
            mvaddch(bullets[i].y, bullets[i].x, 'o');
        }
    }

    mvaddch(ship_y, ship_x, '^');

    refresh();
}

int main(void) {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE); /* Make getch() non-blocking so bullets keep moving */
    curs_set(0);

    int max_y = 0;
    int max_x = 0;
    getmaxyx(stdscr, max_y, max_x);

    int ship_y = calculate_ship_y(max_y);
    int ship_x = max_x / 2;

    Bullet bullets[MAX_BULLETS] = {0};
    int consecutive_shots = 0;
    int on_cooldown = 0;
    long long cooldown_end_ms = 0;
    long long last_bullet_step_ms = get_time_ms();

    int running = 1;
    while (running) {
        long long now_ms = get_time_ms();

        /* End the 3-second cooldown once enough time has elapsed. */
        if (on_cooldown && now_ms >= cooldown_end_ms) {
            on_cooldown = 0;
            consecutive_shots = 0;
        }

        /* Drain all queued key events for this frame. */
        int ch;
        while ((ch = getch()) != ERR) {
            if (ch == 'q' || ch == 'Q') {
                running = 0;
                break;
            } else if (ch == KEY_LEFT || ch == 'a' || ch == 'A') {
                if (ship_x > 0) {
                    ship_x--;
                }
            } else if (ch == KEY_RIGHT || ch == 'd' || ch == 'D') {
                if (ship_x < max_x - 1) {
                    ship_x++;
                }
            } else if (ch == ' ') {
                /* Fire only when not cooling down and there is space above the ship. */
                if (!on_cooldown && ship_y > 0) {
                    spawn_bullet(bullets, MAX_BULLETS, ship_x, ship_y - 1);
                    consecutive_shots++;
                    if (consecutive_shots >= MAX_CONSECUTIVE_SHOTS) {
                        on_cooldown = 1;
                        cooldown_end_ms = now_ms + COOLDOWN_MS;
                    }
                }
            } else if (ch == KEY_RESIZE) {
                getmaxyx(stdscr, max_y, max_x);
                ship_y = calculate_ship_y(max_y);
                if (ship_x >= max_x) {
                    ship_x = (max_x > 0) ? (max_x - 1) : 0;
                }
                clear();
            }
        }

        /* Advance active bullets upward on a steady timer. */
        if (now_ms - last_bullet_step_ms >= BULLET_STEP_MS) {
            update_bullets(bullets, MAX_BULLETS, max_x);
            last_bullet_step_ms = now_ms;
        }

        long long remaining_ms = on_cooldown ? (cooldown_end_ms - now_ms) : 0;
        if (remaining_ms < 0) {
            remaining_ms = 0;
        }

        render_scene(bullets, MAX_BULLETS, ship_x, ship_y, max_y,
                     consecutive_shots, on_cooldown, remaining_ms);

        napms(FRAME_DELAY_MS);
    }

    endwin();
    return 0;
}
