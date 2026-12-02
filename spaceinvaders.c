/* Space Invaders
 *
 * Modeled after the 80's arcade classic Space Invaders. A "tank" moves across
 * the bottom of the screen and shoots at "aliens" that move across and down
 * the screen while dropping bombs. The game is lost if the tank is hit by a
 * bomb or an alien reaches the bottom of the screen. The game is won by
 * shooting down all of the aliens. Includes a menu to adjust speeds and a
 * binary struct-based high score table saved to disk.
 *
 * Structures are defined in "invaderstructs.h".
 */

#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curses.h>
#include <time.h>
#include <unistd.h>
#include "invaderstructs.h"

#define MAX_BOMBS 1000
#define HIGHSCORE_FILE "highscores.dat"
#define HIGHSCORE_MAGIC 0x53494831u

void draw_header(int highscore);
void menu(struct options *settings, const struct highscore_table *highscores);
void gameover(int win, int score, struct highscore_table *highscores);
void load_highscores(struct highscore_table *table);
void save_highscores(const struct highscore_table *table);
void add_highscore(struct highscore_table *table, const char *name, int score);
void show_highscores(const struct highscore_table *table);

/* The main function handles user input, game visuals, and win/loss checks */
int main(void) {
   struct player tank;
   struct alien aliens[30];
   struct shoot shot[3];
   struct bomb bomb[MAX_BOMBS];
   struct options settings;
   struct highscore_table highscores;
   unsigned int loops = 0;
   int input, i, j, currentshots = 0, currentbombs = 0, currentaliens = 30;
   int random = 0, score = 0, win = -1, topscore = 0;
   char tellscore[30];

   /* Initialize ncurses screen, non-blocking input, and arrow keys */
   initscr();
   clear();
   noecho();
   cbreak();
   curs_set(0);
   nodelay(stdscr, 1);
   keypad(stdscr, 1);
   srand((unsigned int)time(NULL));

   /* Load saved high scores struct from disk */
   load_highscores(&highscores);
   if (highscores.count > 0)
      topscore = highscores.entries[0].score;

   /* Set default speeds (smaller tick intervals = faster movement) */
   settings.overall = 15000;
   settings.alien = 12;
   settings.shots = 3;
   settings.bombs = 10;
   settings.bombchance = 5;

   /* Set tank starting position at bottom-center of screen */
   tank.r = LINES - 1;
   tank.c = COLS / 2;
   tank.ch = '^';

   /* Initialize 3 rows of 10 aliens */
   for (i = 0; i < 30; ++i) {
      aliens[i].r = 1 + (i / 10);
      aliens[i].c = (i % 10) * 3;
      aliens[i].pr = aliens[i].r;
      aliens[i].pc = aliens[i].c;
      aliens[i].ch = '#';
      aliens[i].alive = 1;
      aliens[i].direction = 'r';
   }

   /* Initialize player shot pool */
   for (i = 0; i < 3; ++i) {
      shot[i].active = 0;
      shot[i].ch = '*';
   }

   /* Initialize alien bomb pool */
   for (i = 0; i < MAX_BOMBS; ++i) {
      bomb[i].active = 0;
      bomb[i].ch = 'o';
      bomb[i].loop = 0;
   }

   draw_header(topscore);

   /* Main game loop */
   while (1) {
      /* Update score display on row 0 */
      sprintf(tellscore, "%-6d", score);
      move(0, 8);
      addstr(tellscore);

      /* Draw tank */
      move(tank.r, tank.c);
      addch(tank.ch);

      /* Move bombs downward on bomb ticks */
      if (loops % settings.bombs == 0) {
         for (i = 0; i < MAX_BOMBS; ++i) {
            if (bomb[i].active == 1) {
               if (bomb[i].r < LINES) {
                  if (bomb[i].loop != 0) {
                     move(bomb[i].r - 1, bomb[i].c);
                     addch(' ');
                  } else {
                     ++bomb[i].loop;
                  }
                  move(bomb[i].r, bomb[i].c);
                  addch(bomb[i].ch);
                  ++bomb[i].r;
               } else {
                  bomb[i].active = 0;
                  bomb[i].loop = 0;
                  --currentbombs;
                  move(bomb[i].r - 1, bomb[i].c);
                  addch(' ');
               }
            }
         }
      }

      /* Move shots upward and check for alien hits on shot ticks */
      if (loops % settings.shots == 0) {
         for (i = 0; i < 3; ++i) {
            if (shot[i].active == 1) {
               if (shot[i].r > 0) {
                  if (shot[i].r < LINES - 2) {
                     move(shot[i].r + 1, shot[i].c);
                     addch(' ');
                  }

                  /* Check collision against each alive alien's visible position */
                  for (j = 0; j < 30; ++j) {
                     if (aliens[j].alive == 1 && aliens[j].pr == shot[i].r && aliens[j].pc == shot[i].c) {
                        score += 20;
                        aliens[j].alive = 0;
                        shot[i].active = 0;
                        --currentshots;
                        --currentaliens;
                        move(aliens[j].pr, aliens[j].pc);
                        addch(' ');
                        break;
                     }
                  }

                  if (shot[i].active == 1) {
                     move(shot[i].r, shot[i].c);
                     addch(shot[i].ch);
                     --shot[i].r;
                  }
               } else {
                  shot[i].active = 0;
                  --currentshots;
                  move(shot[i].r + 1, shot[i].c);
                  addch(' ');
               }
            }
         }
      }

      /* Move aliens and drop random bombs on alien ticks */
      if (loops % settings.alien == 0) {
         for (i = 0; i < 30; ++i) {
            if (aliens[i].alive == 1) {
               /* Erase previous position and draw at new position */
               move(aliens[i].pr, aliens[i].pc);
               addch(' ');
               move(aliens[i].r, aliens[i].c);
               addch(aliens[i].ch);

               aliens[i].pr = aliens[i].r;
               aliens[i].pc = aliens[i].c;

               /* Randomly drop a bomb from this alien */
               random = 1 + (rand() % 100);
               if ((settings.bombchance - random) >= 0 && currentbombs < MAX_BOMBS) {
                  for (j = 0; j < MAX_BOMBS; ++j) {
                     if (bomb[j].active == 0) {
                        bomb[j].active = 1;
                        ++currentbombs;
                        bomb[j].r = aliens[i].r + 1;
                        bomb[j].c = aliens[i].c;
                        break;
                     }
                  }
               }

               /* Advance alien horizontally, or drop down and reverse at screen edge */
               if (aliens[i].direction == 'l')
                  --aliens[i].c;
               else if (aliens[i].direction == 'r')
                  ++aliens[i].c;

               if (aliens[i].c >= COLS - 2) {
                  ++aliens[i].r;
                  aliens[i].direction = 'l';
               } else if (aliens[i].c <= 0) {
                  ++aliens[i].r;
                  aliens[i].direction = 'r';
               }
            }
         }
      }

      /* Check win/loss conditions */
      if (currentaliens == 0) {
         win = 1;
         break;
      }
      for (i = 0; i < 30; ++i) {
         if (aliens[i].alive == 1 && aliens[i].pr >= LINES - 1) {
            win = 0;
            break;
         }
      }
      for (i = 0; i < MAX_BOMBS; ++i) {
         if (bomb[i].active == 1 && bomb[i].r - 1 == tank.r && bomb[i].c == tank.c) {
            win = 0;
            break;
         }
      }
      if (win != -1)
         break;

      move(0, COLS - 1);
      refresh();
      usleep(settings.overall);
      ++loops;

      /* Read keyboard input and erase old tank before moving */
      input = getch();
      move(tank.r, tank.c);
      addch(' ');

      if (input == 'q')
         win = 2;
      else if (input == KEY_LEFT || input == 'a')
         --tank.c;
      else if (input == KEY_RIGHT || input == 'd')
         ++tank.c;
      else if (input == ' ' && currentshots < 3) {
         for (i = 0; i < 3; ++i) {
            if (shot[i].active == 0) {
               shot[i].active = 1;
               ++currentshots;
               shot[i].r = LINES - 2;
               shot[i].c = tank.c;
               break;
            }
         }
      } else if (input == 'm') {
         menu(&settings, &highscores);
         draw_header(topscore);
      }

      if (win != -1)
         break;

      /* Keep tank inside valid horizontal bounds */
      if (tank.c > COLS - 2)
         tank.c = COLS - 2;
      else if (tank.c < 0)
         tank.c = 0;
   }

   gameover(win, score, &highscores);
   curs_set(1);
   endwin();
   return 0;
}

/* Draws the top HUD bar */
void draw_header(int highscore) {
   char buf[32];
   move(0, 1);
   addstr("SCORE: ");
   sprintf(buf, "HIGH: %d", highscore);
   move(0, 16);
   addstr(buf);
   move(0, (COLS / 2) - 9);
   addstr("--SPACE INVADERS--");
   move(0, COLS - 19);
   addstr("m = menu  q = quit");
}

/* Handles the speed settings & high scores menu */
void menu(struct options *settings, const struct highscore_table *highscores) {
   char option, buf[30];
   int newval;

   clear();
   nodelay(stdscr, 0);

   while (1) {
      clear();
      move(0, 0); addstr("1. Change overall game speed");
      move(1, 0); addstr("2. Change alien motion speed");
      move(2, 0); addstr("3. Change tank shot speed");
      move(3, 0); addstr("4. Change alien bomb speed");
      move(4, 0); addstr("5. Change alien bomb dropping frequency");
      move(5, 0); addstr("6. View high scores");
      move(6, 0); addstr("7. Return to the game");
      move(7, 0); addstr("8. Exit the game");
      move(9, 0); addstr("Enter your option: ");
      refresh();

      option = (char)getch();

      if (option >= '1' && option <= '5') {
         int cur = (option == '1') ? settings->overall :
                   (option == '2') ? settings->alien :
                   (option == '3') ? settings->shots :
                   (option == '4') ? settings->bombs : settings->bombchance;
         sprintf(buf, "Current value: %d", cur);
         move(10, 0); addstr(buf);
         move(11, 0); addstr("Enter new value: ");
         refresh();

         echo();
         curs_set(1);
         getnstr(buf, sizeof(buf) - 1);
         noecho();
         curs_set(0);

         newval = atoi(buf);
         if ((option == '1' && newval < 0) ||
             (option >= '2' && option <= '4' && newval <= 0) ||
             (option == '5' && (newval < 0 || newval > 100))) {
            move(12, 0);
            addstr("ERROR: Invalid value (press any key)");
            getch();
         } else {
            if (option == '1') settings->overall = newval;
            else if (option == '2') settings->alien = newval;
            else if (option == '3') settings->shots = newval;
            else if (option == '4') settings->bombs = newval;
            else settings->bombchance = newval;
         }
      } else if (option == '6') {
         show_highscores(highscores);
      } else if (option == '7') {
         break;
      } else if (option == '8') {
         curs_set(1);
         endwin();
         exit(0);
      }
   }

   clear();
   noecho();
   cbreak();
   nodelay(stdscr, 1);
}

/* Loads struct highscore_table directly from binary file */
void load_highscores(struct highscore_table *table) {
   FILE *fp = fopen(HIGHSCORE_FILE, "rb");
   size_t n = 0;

   if (fp != NULL) {
      n = fread(table, sizeof(struct highscore_table), 1, fp);
      fclose(fp);
   }
   if (n != 1 || table->magic != HIGHSCORE_MAGIC ||
       table->count < 0 || table->count > SI_MAX_HIGHSCORES) {
      memset(table, 0, sizeof(*table));
      table->magic = HIGHSCORE_MAGIC;
      table->count = 0;
   }
}

/* Saves struct highscore_table directly to binary file */
void save_highscores(const struct highscore_table *table) {
   FILE *fp = fopen(HIGHSCORE_FILE, "wb");
   if (fp != NULL) {
      fwrite(table, sizeof(struct highscore_table), 1, fp);
      fclose(fp);
   }
}

/* Inserts a qualifying score into the sorted highscore_table struct and saves it */
void add_highscore(struct highscore_table *table, const char *name, int score) {
   struct highscore entry;
   int i, pos = table->count;

   memset(&entry, 0, sizeof(entry));
   strncpy(entry.name, name[0] ? name : "PLAYER", SI_NAME_LEN - 1);
   entry.score = score;

   for (i = 0; i < table->count; ++i) {
      if (score > table->entries[i].score) {
         pos = i;
         break;
      }
   }
   if (pos >= SI_MAX_HIGHSCORES)
      return;
   if (table->count < SI_MAX_HIGHSCORES)
      ++table->count;
   for (i = table->count - 1; i > pos; --i)
      table->entries[i] = table->entries[i - 1];
   table->entries[pos] = entry;
   table->magic = HIGHSCORE_MAGIC;
   save_highscores(table);
}

/* Displays the high scores stored in struct highscore_table */
void show_highscores(const struct highscore_table *table) {
   int i;
   char line[48];

   clear();
   move(2, (COLS / 2) - 6);
   addstr("HIGH SCORES");
   move(4, (COLS / 2) - 14);
   addstr("RANK  NAME             SCORE");

   if (table->count == 0) {
      move(6, (COLS / 2) - 10);
      addstr("No high scores yet.");
   } else {
      for (i = 0; i < table->count; ++i) {
         sprintf(line, "%-5d %-16s %d", i + 1, table->entries[i].name, table->entries[i].score);
         move(6 + i, (COLS / 2) - 14);
         addstr(line);
      }
   }

   move(13, (COLS / 2) - 12);
   addstr("PRESS ANY KEY TO CONTINUE");
   refresh();
   getch();
}

/* Displays win/lose screen, records qualifying high scores, and shows leaderboard */
void gameover(int win, int score, struct highscore_table *highscores) {
   char buf[48];
   char name[SI_NAME_LEN];

   nodelay(stdscr, 0);
   if (win == 2)
      return;

   clear();
   move((LINES / 2) - 2, (COLS / 2) - 5);
   addstr(win == 1 ? "YOU WIN!" : "YOU LOSE!");
   sprintf(buf, "SCORE: %d", score);
   move((LINES / 2) - 1, (COLS / 2) - 5);
   addstr(buf);

   if (score > 0 && (highscores->count < SI_MAX_HIGHSCORES ||
                     score > highscores->entries[highscores->count - 1].score)) {
      move((LINES / 2) + 1, (COLS / 2) - 14);
      addstr("NEW HIGH SCORE! Enter name: ");
      refresh();
      echo();
      curs_set(1);
      memset(name, 0, sizeof(name));
      getnstr(name, SI_NAME_LEN - 1);
      noecho();
      curs_set(0);
      add_highscore(highscores, name, score);
      show_highscores(highscores);
      return;
   }

   move((LINES / 2) + 1, (COLS / 2) - 11);
   addstr("PRESS ANY KEY TO EXIT");
   move(0, COLS - 1);
   refresh();
   getch();
}
