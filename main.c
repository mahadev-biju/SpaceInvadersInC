#include <ncurses.h>
#include <stdio.h>
#include <string.h>

#define MAX_BULLETS 64
#define MAX_CONSECUTIVE_SHOTS 3
#define TICK_MS 20
#define COOLDOWN_TICKS 60     /* 60 * 50ms = 3000ms (3 seconds) */
#define ENEMY_MOVE_TICKS 6    /* 6 * 50ms = 300ms */

#define ENEMY_ROWS 3
#define ENEMY_COLS 8
#define NUM_ENEMIES (ENEMY_ROWS * ENEMY_COLS)
#define ENEMY_START_Y 2
#define ENEMY_SPACING_X 4
#define ENEMY_SPACING_Y 2
#define SCORE_PER_ENEMY 10
#define MAX_SCORES 100
#define SCORE_FILE "savefile.dat"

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
struct bullet {
    int active; /* 1 while travelling upward, 0 when unused or off-screen */
    int x;
    int y;
};

struct Score {
    char name[50];
    int points;
    int rank;
};

/* Places the player 5 lines above the bottom row (max_y - 1). */
static int calculate_ship_y(int max_y) {
    return (max_y >= 6) ? (max_y - 6) : 0;
}

/* Activates the first available bullet slot at (x, y). */
static void spawn_bullet(struct bullet bullets[], int max_bullets, int x, int y) {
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
static void update_bullets(struct bullet bullets[], int max_bullets, int max_x) {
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

/* Marks any enemy hit by an active bullet as dead and awards +10 points. */
static void check_bullet_hits(struct bullet bullets[], int max_bullets,
                              struct enemy enemies[], int enemy_count,
                              int *score) {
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
                *score += SCORE_PER_ENEMY;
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
static void move_enemies(struct enemy enemies[], int count, int *dir, int max_x) {
    int hit_edge = 0;

    for (int i = 0; i < count; i++) {
        if (enemies[i].isDead) {
            continue;
        }
        int next_x = enemies[i].pos.x + *dir;
        if (next_x < 0 || next_x >= max_x) {
            hit_edge = 1;
            break;
        }
    }

    if (hit_edge) {
        *dir = -(*dir);
        for (int i = 0; i < count; i++) {
            enemies[i].pos.y++;
        }
    } else {
        for (int i = 0; i < count; i++) {
            enemies[i].pos.x += *dir;
        }
    }
}

/* Returns 1 if all enemies have been defeated, 0 otherwise. */
static int all_enemies_dead(const struct enemy enemies[], int count) {
    for (int i = 0; i < count; i++) {
        if (!enemies[i].isDead) {
            return 0;
        }
    }
    return 1;
}

/* Returns 1 if any alive enemy has reached the player's row or screen bottom. */
static int invaders_reached_bottom(const struct enemy enemies[], int count,
                                   int player_y, int max_y) {
    int bottom_y = (player_y < max_y - 1) ? player_y : (max_y - 1);
    for (int i = 0; i < count; i++) {
        if (!enemies[i].isDead && enemies[i].pos.y >= bottom_y) {
            return 1;
        }
    }
    return 0;
}

/* Blocks until the player presses Enter. */
static void wait_for_enter(void) {
    flushinp();
    int ch;
    while ((ch = getch()) != '\n' && ch != '\r' && ch != KEY_ENTER) {
    }
}

/* Displays a centered end-of-game screen and waits for Enter. */
static void show_end_screen(const char *title, const char *subtitle) {
    int max_y = 0;
    int max_x = 0;
    getmaxyx(stdscr, max_y, max_x);

    nodelay(stdscr, FALSE);
    erase();

    int title_y = max_y / 2;
    int title_x = (max_x > (int)strlen(title)) ? (max_x - (int)strlen(title)) / 2 : 0;
    mvprintw(title_y, title_x, "%s", title);

    if (title_y + 2 < max_y) {
        int sub_x = (max_x > (int)strlen(subtitle))
                        ? (max_x - (int)strlen(subtitle)) / 2
                        : 0;
        mvprintw(title_y + 2, sub_x, "%s", subtitle);
    }

    refresh();
    wait_for_enter();
}

/* Displays the game over screen when invaders reach the bottom. */
static void gameOver(void) {
    show_end_screen("GAME OVER", "Invaders reached the bottom! Press Enter to continue");
}

/* Displays the win screen when all invaders are defeated. */
static void win(void) {
    show_end_screen("YOU WIN!", "All invaders defeated! Press Enter to continue");
}

/* Reads saved scores from savefile.dat. */
static int readScore(struct Score s[]) {
    FILE *fp = fopen(SCORE_FILE, "r");
    if (fp == NULL) {
        return 0;
    }

    int n = 0;
    while (n < MAX_SCORES &&
           fscanf(fp, "%49s %d", s[n].name, &s[n].points) == 2) {
        s[n].rank = 0;
        n++;
    }

    fclose(fp);
    return n;
}

/* Adds points to an existing player or appends a new entry. */
static void updateScore(struct Score s[], int *n, const char name[], int points) {
    for (int i = 0; i < *n; i++) {
        if (strcmp(s[i].name, name) == 0) {
            s[i].points += points;
            return;
        }
    }

    if (*n < MAX_SCORES) {
        snprintf(s[*n].name, sizeof(s[*n].name), "%s", name);
        s[*n].points = points;
        (*n)++;
    }
}

/* Sorts scores descending by points and assigns ranks (ties share a rank). */
static void calculateRank(struct Score s[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (s[j].points < s[j + 1].points) {
                struct Score temp = s[j];
                s[j] = s[j + 1];
                s[j + 1] = temp;
            }
        }
    }

    for (int i = 0; i < n; i++) {
        if (i > 0 && s[i].points == s[i - 1].points) {
            s[i].rank = s[i - 1].rank;
        } else {
            s[i].rank = i + 1;
        }
    }
}

/* Writes all scores to savefile.dat. */
static void writeScore(const struct Score s[], int n) {
    FILE *fp = fopen(SCORE_FILE, "w");
    if (fp == NULL) {
        return;
    }

    for (int i = 0; i < n; i++) {
        fprintf(fp, "%s %d\n", s[i].name, s[i].points);
    }

    fclose(fp);
}

/* Displays the full ranked leaderboard in ncurses and waits for Enter. */
static void displayScore(const struct Score s[], int n) {
    int max_y = 0;
    int max_x = 0;
    getmaxyx(stdscr, max_y, max_x);
    (void)max_x;

    nodelay(stdscr, FALSE);
    erase();

    mvprintw(1, 2, "========== LEADERBOARD ==========");
    mvprintw(3, 2, "%-5s %-20s %s", "Rank", "Name", "Points");

    int row = 4;
    for (int i = 0; i < n && row < max_y - 2; i++, row++) {
        mvprintw(row, 2, "%-5d %-20s %d", s[i].rank, s[i].name, s[i].points);
    }

    if (max_y > 1) {
        mvprintw(max_y - 1, 2, "Press Enter to exit");
    }

    refresh();
    wait_for_enter();
}

/* Prompts for a player name, saves the score, and displays the leaderboard. */
static void saveScore(int points) {
    int max_y = 0;
    int max_x = 0;
    getmaxyx(stdscr, max_y, max_x);

    char name[50] = {0};
    nodelay(stdscr, FALSE);
    erase();

    int prompt_y = (max_y > 4) ? (max_y / 2 - 1) : 0;
    int prompt_x = (max_x > 30) ? (max_x - 30) / 2 : 0;
    mvprintw(prompt_y, prompt_x, "Final Score: %d", points);
    mvprintw(prompt_y + 2, prompt_x, "Enter your name: ");
    refresh();

    echo();
    curs_set(1);
    flushinp();
    getnstr(name, (int)sizeof(name) - 1);
    noecho();
    curs_set(0);

    /* Replace whitespace with '_' so fscanf("%49s %d") keeps names intact. */
    for (int i = 0; name[i] != '\0'; i++) {
        if (name[i] == ' ' || name[i] == '\t') {
            name[i] = '_';
        }
    }
    if (name[0] == '\0') {
        snprintf(name, sizeof(name), "%s", "Player");
    }

    struct Score s[MAX_SCORES];
    int n = readScore(s);
    updateScore(s, &n, name, points);
    calculateRank(s, n);
    writeScore(s, n);
    displayScore(s, n);
}

/* Redraws score, enemies (whitespace if dead), bullets, and the player ship. */
static void render_scene(const struct bullet bullets[], int max_bullets,
                         const struct player *player,
                         const struct enemy enemies[], int enemy_count,
                         int score, int max_y, int max_x) {
    erase();
    mvprintw(0, 0, "Score: %d", score);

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

    struct bullet bullets[MAX_BULLETS] = {0};
    int consecutive_shots = 0;
    int cooldown_ticks = 0;
    int score = 0;
    int game_ended = 0;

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
        check_bullet_hits(bullets, MAX_BULLETS, enemies, NUM_ENEMIES, &score);
        if (all_enemies_dead(enemies, NUM_ENEMIES)) {
            win();
            game_ended = 1;
            break;
        }

        enemy_tick++;
        if (enemy_tick >= ENEMY_MOVE_TICKS) {
            enemy_tick = 0;
            move_enemies(enemies, NUM_ENEMIES, &enemy_dir, max_x);
            check_bullet_hits(bullets, MAX_BULLETS, enemies, NUM_ENEMIES, &score);
            if (all_enemies_dead(enemies, NUM_ENEMIES)) {
                win();
                game_ended = 1;
                break;
            }
            if (invaders_reached_bottom(enemies, NUM_ENEMIES, player.pos.y, max_y)) {
                gameOver();
                game_ended = 1;
                break;
            }
        }

        render_scene(bullets, MAX_BULLETS, &player, enemies, NUM_ENEMIES,
                     score, max_y, max_x);

        napms(TICK_MS);
    }

    if (game_ended) {
        saveScore(score);
    }

    endwin();
    return 0;
}
