#include <ncurses.h>
#include <stdio.h>

#define MAX_BULLETS 64
#define MAX_CONSECUTIVE_SHOTS 3
#define TICK_MS 50
#define COOLDOWN_TICKS 60     /* 60 * 50ms = 3000ms (3 seconds) */
#define ENEMY_MOVE_TICKS 6    /* 6 * 50ms = 300ms */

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
    int isDead;
};

/* Represents a single bullet fired by the player. */
typedef struct {
    int active; /* 1 while travelling upward, 0 when unused or off-screen */
    int x;
    int y;
} Bullet;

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

/* Marks any enemy hit by an active bullet as dead and deactivates the bullet. */
static void check_bullet_hits(Bullet bullets[], int max_bullets,
                              struct enemy enemies[], int enemy_count) {
    for (int i = 0; i < max_bullets; i++) {
        if (!bullets[i].active) {
            continue;
        }
        for (int j = 0; j < enemy_count; j++) {
            if (enemies[j].isDead) {
                continue;
            }
            if (bullets[i].x == enemies[j].pos.x &&
                bullets[i].y == enemies[j].pos.y) {
                enemies[j].isDead = 1;
                bullets[i].active = 0;
                break;
            }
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
            enemies[idx].isDead = 0;
        }
    }
}

/* Moves alive enemies horizontally, reversing and stepping down at screen edges. */
static void move_enemies(struct enemy enemies[], int count, int *dir,
                         int max_x, int limit_y) {
    int hit_edge = 0;
    int max_enemy_y = 0;

    for (int i = 0; i < count; i++) {
        if (enemies[i].isDead) {
            continue;
        }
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

/* Redraws enemies (whitespace if dead), bullets, and the player ship. */
static void render_scene(const Bullet bullets[], int max_bullets,
                         const struct player *player,
                         const struct enemy enemies[], int enemy_count,
                         int max_y, int max_x) {
    erase();

    for (int i = 0; i < enemy_count; i++) {
        int ey = enemies[i].pos.y;
        int ex = enemies[i].pos.x;
        if (ey >= 0 && ey < max_y && ex >= 0 && ex < max_x) {
            mvaddch(ey, ex, enemies[i].isDead ? ' ' : 'W');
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
    int enemy_tick = 0;

    Bullet bullets[MAX_BULLETS] = {0};
    int consecutive_shots = 0;
    int cooldown_ticks = 0;

    int running = 1;
    while (running) {
        if (cooldown_ticks > 0) {
            cooldown_ticks--;
            if (cooldown_ticks == 0) {
                consecutive_shots = 0;
            }
        }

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
                if (cooldown_ticks == 0 && player.pos.y > 0) {
                    spawn_bullet(bullets, MAX_BULLETS, player.pos.x, player.pos.y - 1);
                    consecutive_shots++;
                    if (consecutive_shots >= MAX_CONSECUTIVE_SHOTS) {
                        cooldown_ticks = COOLDOWN_TICKS;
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

        update_bullets(bullets, MAX_BULLETS, max_x);
        check_bullet_hits(bullets, MAX_BULLETS, enemies, NUM_ENEMIES);

        enemy_tick++;
        if (enemy_tick >= ENEMY_MOVE_TICKS) {
            enemy_tick = 0;
            move_enemies(enemies, NUM_ENEMIES, &enemy_dir, max_x, player.pos.y);
            check_bullet_hits(bullets, MAX_BULLETS, enemies, NUM_ENEMIES);
        }

        render_scene(bullets, MAX_BULLETS, &player, enemies, NUM_ENEMIES,
                     max_y, max_x);

        napms(TICK_MS);
    }

    endwin();
    return 0;
}
