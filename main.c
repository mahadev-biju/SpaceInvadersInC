#include <ncurses.h>
#include <stdio.h>

int main() {
    initscr();
    cbreak();
    noecho();
    curs_set(0);

    for(int i=0; i<30; i++) {
        clear();
        mvprintw(5, i, "floating");
        refresh();
        napms(100);
    }

    int c;
    while((c=getch()) != 27) {

    }

    endwin();
    return 0;
}
