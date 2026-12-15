#include "game.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <stdint.h>

#include "snake_utils.h"

/* Helper function definitions */
static void set_board_at(game_t *game, unsigned int row, unsigned int col, char ch);
static bool is_tail(char c);
static bool is_head(char c);
static bool is_snake(char c);
static char body_to_tail(char c);
static char head_to_body(char c);
static unsigned int get_next_row(unsigned int cur_row, char c);
static unsigned int get_next_col(unsigned int cur_col, char c);
static void find_head(game_t *game, unsigned int snum);
static char next_square(game_t *game, unsigned int snum);
static void update_tail(game_t *game, unsigned int snum);
static void update_head(game_t *game, unsigned int snum);

/* Task 1 */
game_t *create_default_game() {
  game_t *default_game;

  char top_bottom_row[22] = "####################\n";
  char second_row[22] = "# d>D    *         #\n";
  char middle_row[22] = "#                  #\n";

  default_game = malloc(sizeof(game_t));
  if (default_game == NULL) {
    fprintf(stderr, "Out of memory.\n");
    return NULL;
  }

  default_game->num_rows = 0;
  default_game->num_snakes = 0;

  default_game->snakes = malloc(sizeof(snake_t));
  if (default_game->snakes == NULL) {
    free(default_game);
    fprintf(stderr, "Out of memory.\n");
    return NULL;
  }
  snake_t *snake = default_game->snakes;

  snake->head_row = 2;
  snake->head_col = 4;
  snake->tail_row = 2;
  snake->tail_col = 2;
  snake->live = true;

  default_game->num_snakes = 1;

  default_game->board = malloc(18 * sizeof(char*));
  if (default_game->board == NULL) {
    free_game(default_game);
    fprintf(stderr, "Out of memory.\n");
    return NULL;
  }
  char **board = default_game->board;

  for (int i = 0; i < 18; ++i) {
    board[i] = malloc(22 * sizeof(char));
    if (board[i] == NULL) {
      free_game(default_game);
      fprintf(stderr, "Out of memory.\n");
      return NULL;
    }
    if (i == 0 || i == 17)
      strcpy(board[i], top_bottom_row);
    else if (i == 2)
      strcpy(board[i], second_row);
    else
      strcpy(board[i], middle_row);
    default_game->num_rows += 1;
  }

  return default_game;
}

/* Task 2 */
void free_game(game_t *game) {
  if (game->snakes != NULL)
    free(game->snakes);

  if (game->board != NULL) {
    for (int i = 0; i < game->num_rows; ++i)
      free(game->board[i]);
    free(game->board);
  }

  free(game);
  return;
}

/* Task 3 */
void print_board(game_t *game, FILE *fp) {
  if (fp == NULL) {
    fprintf(stderr, "Error: Could not print board to file.\n");
    exit(1);
  }
  for (int i = 0; i < game->num_rows; ++i) {
    if (game->board[i] == NULL) {
      fprintf(stderr, "Error: Empty board row.\n");
      exit(1);
    }
    fprintf(fp, "%s", game->board[i]);
  }
  return;
}

/*
  Saves the current game into filename. Does not modify the game object.
  (already implemented for you).
*/
void save_board(game_t *game, char *filename) {
  FILE *f = fopen(filename, "w");
  print_board(game, f);
  fclose(f);
}

/* Task 4.1 */

/*
  Helper function to get a character from the board
  (already implemented for you).
*/
char get_board_at(game_t *game, unsigned int row, unsigned int col) { return game->board[row][col]; }

/*
  Helper function to set a character on the board
  (already implemented for you).
*/
static void set_board_at(game_t *game, unsigned int row, unsigned int col, char ch) {
  game->board[row][col] = ch;
}

/*
  Returns true if c is part of the snake's tail.
  The snake consists of these characters: "wasd"
  Returns false otherwise.
*/
static bool is_tail(char c) {
  return c == 'w' || c == 'a' || c == 's' || c == 'd';
}

/*
  Returns true if c is part of the snake's head.
  The snake consists of these characters: "WASDx"
  Returns false otherwise.
*/
static bool is_head(char c) {
  return c == 'W' || c == 'A' || c == 'S' || c == 'D' || c == 'x';
}

/*
  Returns true if c is part of the snake.
  The snake consists of these characters: "wasd^<v>WASDx"
*/
static bool is_snake(char c) {
  bool is_body = c == 'v' || c == '^' || c == '>' || c == '<';
  return is_head(c) || is_tail(c) || is_body;
}

/*
  Converts a character in the snake's body ("^<v>")
  to the matching character representing the snake's
  tail ("wasd").
*/
static char body_to_tail(char c) {
  switch(c) {
    case '^': return 'w';
    case '<': return 'a';
    case 'v': return 's';
    case '>': return 'd';
  }
  // Not body: undefined.
  return '?';
}

/*
  Converts a character in the snake's head ("WASD")
  to the matching character representing the snake's
  body ("^<v>").
*/
static char head_to_body(char c) {
  switch(c) {
    case 'W': return '^';
    case 'A': return '<';
    case 'S': return 'v';
    case 'D': return '>';
  }
  // Not head: undefined.
  return '?';
}

/*
  Returns cur_row + 1 if c is 'v' or 's' or 'S'.
  Returns cur_row - 1 if c is '^' or 'w' or 'W'.
  Returns cur_row otherwise.
*/
static unsigned int get_next_row(unsigned int cur_row, char c) {
  if (c == 'v' || c == 's' || c == 'S')
    return cur_row + 1;
  if (c == '^' || c == 'w' || c == 'W')
    return cur_row - 1;
  return cur_row;
}

/*
  Returns cur_col + 1 if c is '>' or 'd' or 'D'.
  Returns cur_col - 1 if c is '<' or 'a' or 'A'.
  Returns cur_col otherwise.
*/
static unsigned int get_next_col(unsigned int cur_col, char c) {
  if (c == '>' || c == 'd' || c == 'D')
    return cur_col + 1;
  if (c == '<' || c == 'a' || c == 'A')
    return cur_col - 1;
  return cur_col;
}

/*
  Task 4.2

  Helper function for update_game. Return the character in the cell the snake is moving into.

  This function should not modify anything.
*/
static char next_square(game_t *game, unsigned int snum) {
  snake_t* s;
  if (snum >= game->num_snakes) {
    fprintf(stderr, "Error: No snake %d in the game.\n", snum);
    exit(1);
  }

  unsigned int head_row, head_col;
  s = &game->snakes[snum];
  head_row = s->head_row;
  head_col = s->head_col;
  
  char shead;
  unsigned int next_row, next_col;
  shead = get_board_at(game, head_row, head_col);
  next_row = get_next_row(head_row, shead);
  next_col = get_next_col(head_col, shead);

  return get_board_at(game, next_row, next_col);
}

/*
  Task 4.3

  Helper function for update_game. Update the head...

  ...on the board: add a character where the snake is moving

  ...in the snake struct: update the row and col of the head

  Note that this function ignores food, walls, and snake bodies when moving the head.
*/
static void update_head(game_t *game, unsigned int snum) {
  snake_t *s;
  if (snum >= game->num_snakes) {
    fprintf(stderr, "Error: No snake %d in the game.\n", snum);
    exit(1);
  }

  // Current head pos.
  unsigned int head_row, head_col;
  s = &game->snakes[snum];
  head_row = s->head_row;
  head_col = s->head_col;

  // Next head pos.
  char shead;
  unsigned int next_row, next_col;
  shead = get_board_at(game, head_row, head_col);
  next_row = get_next_row(head_row, shead);
  next_col = get_next_col(head_col, shead);

  set_board_at(game, head_row, head_col, head_to_body(shead));
  set_board_at(game, next_row, next_col, shead);
  s->head_row = next_row;
  s->head_col = next_col;

  return;
}

/*
  Task 4.4

  Helper function for update_game. Update the tail...

  ...on the board: blank out the current tail, and change the new
  tail from a body character (^<v>) into a tail character (wasd)

  ...in the snake struct: update the row and col of the tail
*/
static void update_tail(game_t *game, unsigned int snum) {
  snake_t *s;
  if (snum >= game->num_snakes) {
    fprintf(stderr, "Error: No snake %d in the game.\n", snum);
    exit(1);
  }

  // Current tail pos.
  unsigned int tail_row, tail_col;
  s = &game->snakes[snum];
  tail_row = s->tail_row;
  tail_col = s->tail_col;

  // Next tail pos.
  char stail, next_tail;
  unsigned int next_row, next_col;
  stail = get_board_at(game, tail_row, tail_col);
  next_row = get_next_row(tail_row, stail);
  next_col = get_next_col(tail_col, stail);
  next_tail = get_board_at(game, next_row, next_col);

  set_board_at(game, tail_row, tail_col, ' ');
  set_board_at(game, next_row, next_col, body_to_tail(next_tail));
  s->tail_row = next_row;
  s->tail_col = next_col;

  return;
}

/* Task 4.5 */
void update_game(game_t *game, int (*add_food)(game_t *game)) {
  for (unsigned int i = 0; i < game->num_snakes; ++i) {
    snake_t *s = &game->snakes[i];

    if (!s->live)
      continue;
    
    char next = next_square(game, i);
    if (next == '#' || is_snake(next)) {
      set_board_at(game, s->head_row, s->head_col, 'x');
      s->live = false;
    } else if (next == '*') {
      update_head(game, i);
      add_food(game);
    } else {
      update_head(game, i);
      update_tail(game, i);
    }
  }

  return;
}

/* Task 5.1 */
char *read_line(FILE *fp) {
  char buf[256];
  char *line = NULL;
  size_t length = 0;
  size_t capacity = 0;

  errno = 0;

  if (fgets(buf, sizeof(buf), fp) != NULL) {
    size_t chunk_length = strlen(buf);

    if (chunk_length > SIZE_MAX - length - 1) {
      free(line);
      errno = ENOMEM;
      return NULL;
    }

    size_t needed = length + chunk_length + 1;
    if (needed > capacity) {
      size_t new_capacity = capacity == 0 ? sizeof buf : capacity;

      while (new_capacity < needed) {
        if (new_capacity > SIZE_MAX / 2) {
          new_capacity = needed;
          break;
        }
        new_capacity *= 2;
      }

      char *new_line = realloc(line, new_capacity);
      if (new_line == NULL) {
        free(line);
        errno = ENOMEM;
        return NULL;
      }

      line = new_line;
      capacity = new_capacity;
    }

    strcpy(line + length, buf);
    length += chunk_length;
    if (length > 0 && line[length - 1] == '\n') {
      errno = 0;
      return line;
    }
  }

  // I/O read error.
  if (ferror(fp)) {
    free(line);
    errno = EIO;
    return NULL;
  }

  // Normal EOF.
  errno = 0;
  return line;
}

/* Task 5.2 */
game_t *load_board(FILE *fp) {
  game_t* game = malloc(sizeof(game_t));
  if (game == NULL) {
    fprintf(stderr, "Out of memory.\n");
    return NULL;
  }

  game->board = NULL;
  game->num_rows = 0;
  game->num_snakes = 0;
  game->snakes = NULL;

  char* line = read_line(fp);
  while(line != NULL) {
    size_t new_count = game->num_rows + 1;

    char **new_board = realloc(game->board, new_count * sizeof(char*));
    if (new_board == NULL) {
      fprintf(stderr, "Out of memory.\n");
      free(line);
      free_game(game);
      return NULL;
    }
    game->board = new_board;

    game->board[game->num_rows] = line;
    game->num_rows += 1;

    line = read_line(fp);
  }

  if (errno != 0) {
    perror("read_line");
    free_game(game);
    return NULL;
  }

  return game;
}

/*
  Task 6.1

  Helper function for initialize_snakes.
  Given a snake struct with the tail row and col filled in,
  trace through the board to find the head row and col, and
  fill in the head row and col in the struct.
*/
static void find_head(game_t *game, unsigned int snum) {
  snake_t *snake = &game->snakes[snum];
  unsigned int row, col;
  row = snake->tail_row;
  col = snake->tail_col;
  char c = get_board_at(game, row, col);

  while(!is_head(c)) {
    row = get_next_row(row, c);
    col = get_next_col(col, c);
    c = get_board_at(game, row, col);
  }
  snake->head_row = row;
  snake->head_col = col;

  return;
}

/* Task 6.2 */
game_t *initialize_snakes(game_t *game) {
  for (unsigned int i = 0; i < game->num_rows; ++i) {
    size_t row_len = strlen(game->board[i]);
    if (row_len > UINT_MAX) {
      fprintf(stderr, "Board row is too long.\n");
      return NULL;
    }

    unsigned int num_col = (unsigned int)row_len;
    for (unsigned int j = 0; j < num_col; ++j) {
      if(is_tail(get_board_at(game, i, j))) {
        size_t new_count = game->num_snakes + 1;

        snake_t *new_snakes = realloc(game->snakes, new_count * sizeof(snake_t));
        if (new_snakes == NULL) {
          fprintf(stderr, "Out of memory.\n");
          return NULL;
        }
        game->snakes = new_snakes;

        snake_t *next_snake = &game->snakes[game->num_snakes];
        next_snake->tail_row = i;
        next_snake->tail_col = j;

        find_head(game, game->num_snakes);
        next_snake->live = true;
        game->num_snakes += 1;
      }
    }
  }
  return game;
}
