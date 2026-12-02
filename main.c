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
#define ENEMY_STEP_MS 300LL
#define FRAME_DELAY_MS 16

#define ENEMY_ROWS 3
#define ENEMY_COLS 8
#define NUM_ENEMIES (ENEMY_ROWS * ENEMY_COLS)
#define ENEMY_START_Y 2
#define ENEMY_SPACING_X 4
#define ENEMY_SPACING_Y 2

struct point {
    int x, y;
};

struct player {
    struct point pos;
    int health;
};

struct enemy {
    struct point pos;
};

/* Represents a single bullet fired by the player. */
typedef struct {
    int active; /* 1 while travelling upward, 0 when unused or off-screen */
    int x;
    int y;
} Bullet;

/*
 * Returns the current monotonic clock time in milliseconds.
 * Using a monotonic clock ensures bullet speed, enemy movement, and the
 * 3-second cooldown stay accurate regardless of how often keys are pressed.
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

/* Initializes the enemy formation centered near the top of the screen. */
static void init_enemies(struct enemy enemies[], int max_x) {
    int formation_width = (ENEMY_COLS - 1) * ENEMY_SPACING_X + 1;
    int start_x = (max_x > formation_width) ? (max_x - formation_width) / 2 : 0;

    for (int r = 0; r < ENEMY_ROWS; r++) {
        for (int c = 0; c < ENEMY_COLS; c++) {
            int idx = r * ENEMY_COLS + c;
            enemies[idx].pos.x = start_x + c * ENEMY_SPACING_X;
            enemies[idx].pos.y = ENEMY_START_Y + r * ENEMY_SPACING_Y;
        }
    }
}

/* Moves enemies horizontally, reversing and stepping down at screen edges. */
static void move_enemies(struct enemy enemies[], int count, int *dir,
                         int max_x, int limit_y) {
    int hit_edge = 0;
    int max_enemy_y = 0;

    for (int i = 0; i < count; i++) {
        int next_x = enemies[i].pos.x + *dir;
        if (next_x < 0 || next_x >= max_x) {
            hit_edge = 1;
        }
        if (enemies[i].pos.y > max_enemy_y) {
            max_enemy_y = enemies[i].pos.y;
        }
    }

    if (hit_edge) {
        *dir = -(*dir);
        if (max_enemy_y < limit_y) {
            for (int i = 0; i < count; i++) {
                enemies[i].pos.y++;
            }
        }
    } else {
        for (int i = 0; i < count; i++) {
            enemies[i].pos.x += *dir;
        }
    }
}

/* Redraws bullets, enemies, and the player ship. */
static void render_scene(const Bullet bullets[], int max_bullets,
                         const struct player *player,
                         const struct enemy enemies[], int enemy_count,
                         int max_y, int max_x) {
    erase();

    for (int i = 0; i < enemy_count; i++) {
        int ey = enemies[i].pos.y;
        int ex = enemies[i].pos.x;
        if (ey >= 0 && ey < max_y && ex >= 0 && ex < max_x) {
            mvaddch(ey, ex, 'W');
        }
    }

    for (int i = 0; i < max_bullets; i++) {
        if (bullets[i].active) {
            mvaddch(bullets[i].y, bullets[i].x, 'o');
        }
    }

    if (player->pos.y >= 0 && player->pos.y < max_y &&
        player->pos.x >= 0 && player->pos.x < max_x) {
        mvaddch(player->pos.y, player->pos.x, '^');
    }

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

    struct player player = {
        .pos = {
            .x = max_x / 2,
            .y = calculate_ship_y(max_y),
        },
        .health = 3,
    };

    struct enemy enemies[NUM_ENEMIES];
    init_enemies(enemies, max_x);
    int enemy_dir = 1;

    Bullet bullets[MAX_BULLETS] = {0};
    int consecutive_shots = 0;
    int on_cooldown = 0;
    long long cooldown_end_ms = 0;
    long long last_bullet_step_ms = get_time_ms();
    long long last_enemy_step_ms = last_bullet_step_ms;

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
                if (player.pos.x > 0) {
                    player.pos.x--;
                }
            } else if (ch == KEY_RIGHT || ch == 'd' || ch == 'D') {
                if (player.pos.x < max_x - 1) {
                    player.pos.x++;
                }
            } else if (ch == ' ') {
                /* Fire only when not cooling down and there is space above the ship. */
                if (!on_cooldown && player.pos.y > 0) {
                    spawn_bullet(bullets, MAX_BULLETS, player.pos.x, player.pos.y - 1);
                    consecutive_shots++;
                    if (consecutive_shots >= MAX_CONSECUTIVE_SHOTS) {
                        on_cooldown = 1;
                        cooldown_end_ms = now_ms + COOLDOWN_MS;
                    }
                }
            } else if (ch == KEY_RESIZE) {
                getmaxyx(stdscr, max_y, max_x);
                player.pos.y = calculate_ship_y(max_y);
                if (player.pos.x >= max_x) {
                    player.pos.x = (max_x > 0) ? (max_x - 1) : 0;
                }
                clear();
            }
        }

        /* Advance active bullets upward on a steady timer. */
        if (now_ms - last_bullet_step_ms >= BULLET_STEP_MS) {
            update_bullets(bullets, MAX_BULLETS, max_x);
            last_bullet_step_ms = now_ms;
        }

        /* Advance enemies on a steady timer. */
        if (now_ms - last_enemy_step_ms >= ENEMY_STEP_MS) {
            move_enemies(enemies, NUM_ENEMIES, &enemy_dir, max_x, player.pos.y);
            last_enemy_step_ms = now_ms;
        }

        render_scene(bullets, MAX_BULLETS, &player, enemies, NUM_ENEMIES,
                     max_y, max_x);

        napms(FRAME_DELAY_MS);
    }

    endwin();
    return 0;
}
