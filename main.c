#include <stdio.h>
#include <ncurses.h>

struct point {
    int x, y;
};

struct player {
    struct point pos;
    int health;
};

static int calculate_ship_y(int max_y) {
    return (max_y >= 6) ? (max_y - 6) : 0;
}

int main(void) {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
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
    mvaddch(player.pos.y, player.pos.x, '^');
    refresh();
    int ch;
    while ((ch = getch()) != 'q' && ch != 'Q') {
        struct point prev = player.pos;
        if (ch == KEY_LEFT || ch == 'a' || ch == 'A') {
            if (player.pos.x > 0) {
                player.pos.x--;
            }
        } else if (ch == KEY_RIGHT || ch == 'd' || ch == 'D') {
            if (player.pos.x < max_x - 1) {
                player.pos.x++;
            }
        } else if (ch == KEY_RESIZE) {
            getmaxyx(stdscr, max_y, max_x);
            player.pos.y = calculate_ship_y(max_y);
            if (player.pos.x >= max_x) {
                player.pos.x = (max_x > 0) ? (max_x - 1) : 0;
            }
            clear();
        }
        if (prev.y != player.pos.y || prev.x != player.pos.x) {
            mvaddch(prev.y, prev.x, ' ');
        }
        mvaddch(player.pos.y, player.pos.x, '^');
        refresh();
    }
    endwin();
    return 0;
}
