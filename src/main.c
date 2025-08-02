#include <stdlib.h>
#include <errno.h>
#include <ncurses.h>
#include <stdbool.h>
#include <signal.h>
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#define MAX_CHARS_LINE 128
#define MAX_LINES 4096
#define INFO_LINE_OFFSET 1

typedef enum {
	MODE_NORMAL,
	MODE_INSERT,
	MODE_REPLACE,
	MODE_COMMAND,
} EDIT_MODE;

struct Position {
	int row;
	int col;
};

_Atomic(bool) quit = false;

char **lines;
int ch = 0;
EDIT_MODE mode = MODE_NORMAL;

struct Position cursor = {0, 0};

void mode_normal(void) {
	switch(ch) {
	case 'i':
		mode = MODE_INSERT;
		break;
	case 'h': // LEFT
		if (cursor.col > 0) {
			cursor.col -= 1;
		}
		break;
	case 'j': // DOWN
		if (cursor.row < MAX_LINES) {
			cursor.row += 1;
		}
		break;
	case 'k': // UP
		if (cursor.row > 0) {
			cursor.row -= 1;
		}
		break;
	case 'l': // RIGHT
		if (cursor.col < MAX_CHARS_LINE - 1) {
			cursor.col += 1;
		}
		break;
	case 'Q': // QUIT
		atomic_store(&quit, true);
		break;
	case '0':
		cursor.col = 0;
		break;
	case '$':
		while (cursor.col < MAX_CHARS_LINE - 1 && lines[cursor.row][cursor.col] != '\0') {
			cursor.col += 1;
		}
		break;
	case 'w':
		while (cursor.col < MAX_CHARS_LINE - 1 && lines[cursor.row][cursor.col] != '\0' && lines[cursor.row][cursor.col] != ' ') {
			cursor.col += 1;
		}
		while (cursor.col < MAX_CHARS_LINE - 1 && lines[cursor.row][cursor.col] != '\0' && lines[cursor.row][cursor.col] == ' ') {
			cursor.col += 1;
		}
		break;
	}
}

void mode_insert(void) {
	char *last_line;

	if (32 <= ch && ch <= 126 && cursor.col < MAX_CHARS_LINE - 1) {
		lines[cursor.row][cursor.col] = (char)ch;
		// Replace any preceding nulls with space
		for (int i = 0; i < cursor.col; ++i) {
			if (lines[cursor.row][i] == '\0') {
				lines[cursor.row][i] = ' ';
			}
		}
		cursor.col += 1;
		lines[cursor.row][cursor.col] = '\0';
	} else if (ch == KEY_BACKSPACE && cursor.col > 0) {
		cursor.col -= 1;
		lines[cursor.row][cursor.col] = '\0';
	} else if (ch == 27) {
		mode = MODE_NORMAL;
	} else if (ch == 10) {
		if (cursor.row >= MAX_LINES) {
			return;
		}
		cursor.row += 1;
		cursor.col = 0;
		last_line = lines[MAX_LINES - 1];
		memmove(lines + cursor.row + 1, lines + cursor.row, sizeof(char *) * (MAX_LINES - cursor.row));
		lines[cursor.row] = last_line;
		if (lines[cursor.row][cursor.col] != '\0') {
			// copy shit yo
		}
	}
}

void (*mode_vtable[])(void) = {
	mode_normal,
	mode_insert,
};

void signal_handler(int signum) {
	// Save?
	switch (signum) {
	case SIGINT:
	case SIGTERM:
		atomic_store(&quit, true);
		break;
	}
}

int main(void) {
	// Handle signals
	struct sigaction sa = {0};

	sa.sa_handler = signal_handler;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;

	if (sigaction(SIGINT, &sa, NULL) == -1) {
		fprintf(stderr, "[%d] error %d: failed to register action\n", __LINE__, errno);
		return 0;
	}

	if (sigaction(SIGTERM, &sa, NULL) == -1) {
		fprintf(stderr, "[%d] error %d: failed to register action\n", __LINE__, errno);
		return 0;
	}

	// Initialize
	initscr();
	cbreak();
	keypad(stdscr, true);
	noecho();
	nodelay(stdscr, true);

    lines = (char **)malloc(MAX_LINES * sizeof(char *));
	for (int i = 0; i < MAX_LINES; ++i) {
		lines[i] = (char *)malloc(MAX_CHARS_LINE * sizeof(char));
		for (int j = 0; j < MAX_CHARS_LINE; ++j) {
			lines[i][j] = '\0';
		}
	}

	move(LINES - INFO_LINE_OFFSET, 0);
	printw("\nCOLUMNS: %d    LINES: %d\n", COLS, LINES);
	move(cursor.row, cursor.col);

	bool quit_local = false;
	while(!quit_local) {
		ch = getch();

		if (ch == ERR) {
			quit_local = atomic_load(&quit);
			continue;
		}

		mode_vtable[mode]();

		clear();

		// DRAW TEXT
		for (int i = 0; i < LINES; ++i) {
			addnstr(lines[i], MIN(COLS, MAX_CHARS_LINE));
			addch('\n');
		}

		// DRAW INFO
		move(LINES - INFO_LINE_OFFSET, 0);
		printw("ch: %d", ch);
		move(LINES - INFO_LINE_OFFSET, COLS - 16);
		printw("%d, %d", cursor.row + 1, cursor.col + 1);

		// RESET CURSOR
		move(cursor.row, cursor.col);
		refresh();

		quit_local = atomic_load(&quit);
	}

	// CLEANUP
	for (int i = 0; i < MAX_LINES; ++i) {
		free(lines[i]);
	}
	free(lines);
	endwin();
 
    return 0;
}
