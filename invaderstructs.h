/* Space Invaders */

/* Header file containing the data structures used by Space Invaders */

#ifndef INVADERSTRUCTS_H
#define INVADERSTRUCTS_H

/* Array capacities used by Space Invaders and highscore_table */
#define SI_NUM_ALIENS 30
#define SI_MAX_SHOTS 3
#define SI_MAX_BOMBS 100
#define SI_MAX_HIGHSCORES 5
#define SI_NAME_LEN 16

/* Player tank position and display character */
struct player {
	int r,c;
	char ch;
};

/* Individual alien state, position, movement direction, and display character */
struct alien {
	int r,c;
	int pr,pc;
	int alive; /* 1=alive 0=destroyed */
	char direction; /* 'l'=left 'r'=right */
	char ch;
};

/* Player projectile fired upward from the tank */
struct shoot {
	int r,c;
	int active; /* 1=active 0=inactive */
	char ch;
};

/* Alien bomb falling downward toward the tank */
struct bomb {
	int r,c;
	int active; /* 1=active 0=inactive */
	int loop; /* used to prevent alien from flashing when bomb is dropped */
	char ch;
};

/* Game speed and bomb-drop settings adjustable from the menu */
struct options {
	int overall,alien,shots,bombs,bombchance;
};

/* Single leaderboard entry stored in binary high-score file */
struct highscore {
	char name[SI_NAME_LEN];
	int score;
};

/* Full leaderboard saved and loaded as a single struct */
struct highscore_table {
	unsigned int magic; /* File signature to verify valid data */
	int count;          /* Number of valid entries (0..SI_MAX_HIGHSCORES) */
	struct highscore entries[SI_MAX_HIGHSCORES];
};

#endif /* INVADERSTRUCTS_H */
