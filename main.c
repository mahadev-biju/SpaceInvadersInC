#include <stdio.h>
#include <ncurses.h>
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
    int ship_y = calculate_ship_y(max_y);
    int ship_x = max_x / 2;
    mvaddch(ship_y, ship_x, '^');
    refresh();
    int ch;
    while ((ch = getch()) != 'q' && ch != 'Q') {
        int prev_y = ship_y;
        int prev_x = ship_x;
        if (ch == KEY_LEFT || ch == 'a' || ch == 'A') {
            if (ship_x > 0) {
                ship_x--;
            }
        } else if (ch == KEY_RIGHT || ch == 'd' || ch == 'D') {
            if (ship_x < max_x - 1) {
                ship_x++;
            }
        } else if (ch == KEY_RESIZE) {
            getmaxyx(stdscr, max_y, max_x);
            ship_y = calculate_ship_y(max_y);
            if (ship_x >= max_x) {
                ship_x = (max_x > 0) ? (max_x - 1) : 0;
            }
            clear();
        }
        if (prev_y != ship_y || prev_x != ship_x) {
            mvaddch(prev_y, prev_x, ' ');
        }
        mvaddch(ship_y, ship_x, '^');
        refresh();
    }
    endwin();
    return 0;
}
