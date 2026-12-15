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

/*
 * Error contract (without changing game.h): public operations clear errno on
 * success and set it on failure. Pointer functions return NULL, character
 * functions return '\0', and void functions return early. EOF is not an error.
 * Helpers propagate errors without printing or exiting. free_game preserves errno.
 * initialize_snakes borrows game: failure leaves it unchanged and caller-owned.
 */
static bool game_error(int error) {
  errno = error;
  return false;
}

/* Geometric growth, with checked arithmetic and no ownership change on failure. */
static void *reserve_array(void *array, size_t needed, size_t *capacity, size_t size) {
  if (needed <= *capacity)
    return array;

  size_t limit = SIZE_MAX / size;
  if (needed > limit) {
    game_error(EOVERFLOW);
    return NULL;
  }

  size_t next = *capacity == 0 ? 1 : *capacity;
  while (next < needed) {
    if (next > limit / 2) {
      next = needed;
      break;
    }
    next *= 2;
  }

  void *replacement = realloc(array, next * size);
  if (replacement == NULL) {
    game_error(ENOMEM);
    return NULL;
  }
  *capacity = next;
  errno = 0;
  return replacement;
}

static game_t *new_game(void) {
  game_t *game = malloc(sizeof *game);
  if (game == NULL) {
    game_error(ENOMEM);
    return NULL;
  }
  *game = (game_t){0};
  errno = 0;
  return game;
}

static bool valid_cell(game_t *game, unsigned int row, unsigned int col) {
  if (game == NULL || game->board == NULL || row >= game->num_rows ||
      game->board[row] == NULL)
    return game_error(EINVAL);
  if (col >= strcspn(game->board[row], "\n"))
    return game_error(ERANGE);
  return true;
}

static snake_t *get_snake(game_t *game, unsigned int snum) {
  if (game == NULL || game->snakes == NULL || snum >= game->num_snakes) {
    game_error(EINVAL);
    return NULL;
  }
  return &game->snakes[snum];
}

static bool next_position(game_t *game, unsigned int row, unsigned int col,
                         unsigned int *next_row, unsigned int *next_col) {
  if (!valid_cell(game, row, col))
    return false;
  char c = game->board[row][col];
  if (strchr("wasd^<v>WASD", c) == NULL)
    return game_error(EINVAL);
  *next_row = get_next_row(row, c);
  if (errno != 0)
    return false;
  *next_col = get_next_col(col, c);
  if (errno != 0)
    return false;
  return valid_cell(game, *next_row, *next_col);
}

/* Task 1 */
game_t *create_default_game() {
  const char *top_bottom_row = "####################\n";
  const char *second_row = "# d>D    *         #\n";
  const char *middle_row = "#                  #\n";
  errno = 0;
  game_t *game = new_game();
  if (game == NULL)
    return NULL;

  game->snakes = malloc(sizeof *game->snakes);
  if (game->snakes == NULL)
    goto out_of_memory;
  *game->snakes = (snake_t){.tail_row = 2, .tail_col = 2,
                           .head_row = 2, .head_col = 4, .live = true};
  game->num_snakes = 1;

  game->board = malloc(18 * sizeof *game->board);
  if (game->board == NULL)
    goto out_of_memory;

  for (unsigned int i = 0; i < 18; ++i) {
    const char *row = i == 0 || i == 17 ? top_bottom_row :
                      i == 2 ? second_row : middle_row;
    game->board[i] = malloc(strlen(row) + 1);
    if (game->board[i] == NULL)
      goto out_of_memory;
    strcpy(game->board[i], row);
    ++game->num_rows;
  }
  errno = 0;
  return game;

out_of_memory:
  game_error(ENOMEM);
  free_game(game);
  return NULL;
}

/* Task 2 */
void free_game(game_t *game) {
  if (game == NULL)
    return;
  int error = errno;
  free(game->snakes);
  if (game->board != NULL) {
    for (unsigned int i = 0; i < game->num_rows; ++i)
      free(game->board[i]);
    free(game->board);
  }
  free(game);
  errno = error;
}

/* Task 3 */
void print_board(game_t *game, FILE *fp) {
  errno = 0;
  if (game == NULL || fp == NULL || (game->num_rows != 0 && game->board == NULL)) {
    game_error(EINVAL);
    return;
  }
  for (unsigned int i = 0; i < game->num_rows; ++i) {
    if (game->board[i] == NULL) {
      game_error(EINVAL);
      return;
    }
    if (fputs(game->board[i], fp) == EOF) {
      game_error(errno == 0 ? EIO : errno);
      return;
    }
  }
  errno = 0;
}

/* Saves the current game into filename. Does not modify the game object. */
void save_board(game_t *game, char *filename) {
  errno = 0;
  if (game == NULL || filename == NULL) {
    game_error(EINVAL);
    return;
  }
  FILE *f = fopen(filename, "w");
  if (f == NULL) {
    game_error(errno == 0 ? EIO : errno);
    return;
  }
  print_board(game, f);
  int error = errno;
  if (fclose(f) == EOF && error == 0)
    error = errno == 0 ? EIO : errno;
  errno = error;
}

/* Task 4.1 */

/* Helper function to get a character from the board. */
char get_board_at(game_t *game, unsigned int row, unsigned int col) {
  errno = 0;
  if (game == NULL || game->board == NULL || row >= game->num_rows ||
      game->board[row] == NULL) {
    game_error(EINVAL);
    return '\0';
  }
  /* Reading the string terminator is allowed by the existing interface. */
  if (col > strlen(game->board[row])) {
    game_error(ERANGE);
    return '\0';
  }
  return game->board[row][col];
}

/* Helper function to set a character on the board. */
static void set_board_at(game_t *game, unsigned int row, unsigned int col, char ch) {
  errno = 0;
  if (!valid_cell(game, row, col))
    return;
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
  if (c == 'v' || c == 's' || c == 'S') {
    if (cur_row == UINT_MAX) {
      game_error(ERANGE);
      return cur_row;
    }
    return cur_row + 1;
  }
  if (c == '^' || c == 'w' || c == 'W') {
    if (cur_row == 0) {
      game_error(ERANGE);
      return cur_row;
    }
    return cur_row - 1;
  }
  return cur_row;
}

/*
  Returns cur_col + 1 if c is '>' or 'd' or 'D'.
  Returns cur_col - 1 if c is '<' or 'a' or 'A'.
  Returns cur_col otherwise.
*/
static unsigned int get_next_col(unsigned int cur_col, char c) {
  if (c == '>' || c == 'd' || c == 'D') {
    if (cur_col == UINT_MAX) {
      game_error(ERANGE);
      return cur_col;
    }
    return cur_col + 1;
  }
  if (c == '<' || c == 'a' || c == 'A') {
    if (cur_col == 0) {
      game_error(ERANGE);
      return cur_col;
    }
    return cur_col - 1;
  }
  return cur_col;
}

/*
  Task 4.2

  Helper function for update_game. Return the character in the cell the snake is moving into.

  This function should not modify anything.
*/
static char next_square(game_t *game, unsigned int snum) {
  errno = 0;
  snake_t *s = get_snake(game, snum);
  if (s == NULL)
    return '\0';
  unsigned int next_row, next_col;
  if (!next_position(game, s->head_row, s->head_col, &next_row, &next_col))
    return '\0';
  if (head_to_body(game->board[s->head_row][s->head_col]) == '?') {
    game_error(EINVAL);
    return '\0';
  }
  return game->board[next_row][next_col];
}

/*
  Task 4.3

  Helper function for update_game. Update the head...

  ...on the board: add a character where the snake is moving

  ...in the snake struct: update the row and col of the head

  Note that this function ignores food, walls, and snake bodies when moving the head.
*/
static void update_head(game_t *game, unsigned int snum) {
  errno = 0;
  snake_t *s = get_snake(game, snum);
  if (s == NULL)
    return;
  unsigned int next_row, next_col;
  if (!next_position(game, s->head_row, s->head_col, &next_row, &next_col))
    return;
  char head = game->board[s->head_row][s->head_col];
  char body = head_to_body(head);
  if (body == '?') {
    game_error(EINVAL);
    return;
  }
  game->board[s->head_row][s->head_col] = body;
  game->board[next_row][next_col] = head;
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
  errno = 0;
  snake_t *s = get_snake(game, snum);
  if (s == NULL)
    return;
  unsigned int next_row, next_col;
  if (!next_position(game, s->tail_row, s->tail_col, &next_row, &next_col))
    return;
  char tail = body_to_tail(game->board[next_row][next_col]);
  if (!is_tail(game->board[s->tail_row][s->tail_col]) || tail == '?') {
    game_error(EINVAL);
    return;
  }
  game->board[s->tail_row][s->tail_col] = ' ';
  game->board[next_row][next_col] = tail;
  s->tail_row = next_row;
  s->tail_col = next_col;

  return;
}

/* Task 4.5 */
void update_game(game_t *game, int (*add_food)(game_t *game)) {
  errno = 0;
  if (game == NULL || (game->num_snakes != 0 && game->snakes == NULL)) {
    game_error(EINVAL);
    return;
  }
  for (unsigned int i = 0; i < game->num_snakes; ++i) {
    snake_t *s = &game->snakes[i];

    if (!s->live)
      continue;

    char next = next_square(game, i);
    if (errno != 0)
      return;
    if (next == '#' || is_snake(next)) {
      set_board_at(game, s->head_row, s->head_col, 'x');
      s->live = false;
    } else if (next == '*') {
      if (add_food == NULL) {
        game_error(EINVAL);
        return;
      }
      update_head(game, i);
      if (errno != 0)
        return;
      add_food(game);
    } else {
      update_head(game, i);
      if (errno != 0)
        return;
      update_tail(game, i);
    }
    if (errno != 0)
      return;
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
  if (fp == NULL) {
    game_error(EINVAL);
    return NULL;
  }

  while (fgets(buf, sizeof buf, fp) != NULL) {
    if (ferror(fp)) {
      game_error(errno == 0 ? EIO : errno);
      goto fail;
    }
    size_t chunk_length = strlen(buf);

    if (chunk_length > SIZE_MAX - length - 1) {
      game_error(EOVERFLOW);
      goto fail;
    }

    size_t needed = length + chunk_length + 1;
    char *new_line = reserve_array(line, needed, &capacity, sizeof *line);
    if (new_line == NULL)
      goto fail;
    line = new_line;

    memcpy(line + length, buf, chunk_length + 1);
    length += chunk_length;
    if (length > 0 && line[length - 1] == '\n') {
      errno = 0;
      return line;
    }
  }

  // I/O read error.
  if (ferror(fp)) {
    game_error(errno == 0 ? EIO : errno);
    goto fail;
  }

  // Normal EOF.
  errno = 0;
  return line;

fail: {
    int error = errno;
    free(line);
    errno = error;
    return NULL;
  }
}

/* Task 5.2 */
game_t *load_board(FILE *fp) {
  errno = 0;
  if (fp == NULL) {
    game_error(EINVAL);
    return NULL;
  }
  game_t *game = new_game();
  if (game == NULL)
    return NULL;
  size_t capacity = 0;
  char *line = NULL;

  while ((line = read_line(fp)) != NULL) {
    if (game->num_rows == UINT_MAX || strlen(line) > UINT_MAX) {
      game_error(EOVERFLOW);
      goto fail;
    }
    size_t new_count = (size_t)game->num_rows + 1;
    char **new_board = reserve_array(game->board, new_count, &capacity,
                                     sizeof *game->board);
    if (new_board == NULL)
      goto fail;
    game->board = new_board;
    game->board[game->num_rows] = line;
    ++game->num_rows;
    line = NULL;  /* Ownership has moved to game. */
  }
  if (errno != 0)
    goto fail;
  return game;

fail: {
    int error = errno;
    free(line);
    free_game(game);
    errno = error;
    return NULL;
  }
}

/* Cache row widths so tracing a long snake does not repeatedly call strlen. */
static bool board_lengths(game_t *game, size_t **lengths, size_t *cells) {
  *lengths = NULL;
  *cells = 0;
  if (game == NULL || (game->num_rows != 0 && game->board == NULL))
    return game_error(EINVAL);
  if (game->num_rows == 0)
    return true;
  size_t capacity = 0;
  *lengths = reserve_array(NULL, game->num_rows, &capacity, sizeof **lengths);
  if (*lengths == NULL)
    return false;

  for (unsigned int i = 0; i < game->num_rows; ++i) {
    if (game->board[i] == NULL)
      return game_error(EINVAL);
    size_t length = strlen(game->board[i]);
    if (length > UINT_MAX || length > SIZE_MAX - *cells)
      return game_error(EOVERFLOW);
    if (length != 0 && game->board[i][length - 1] == '\n')
      --length;
    (*lengths)[i] = length;
    *cells += length;
  }
  return true;
}

static bool trace_head(game_t *game, snake_t *snake, const size_t *lengths,
                      size_t cells) {
  unsigned int row = snake->tail_row;
  unsigned int col = snake->tail_col;
  for (size_t steps = 0; steps < cells; ++steps) {
    if (row >= game->num_rows || col >= lengths[row])
      return game_error(ERANGE);
    char c = game->board[row][col];
    if (steps != 0 && is_head(c)) {
      snake->head_row = row;
      snake->head_col = col;
      snake->live = c != 'x';
      return true;
    }
    if (steps == 0 ? !is_tail(c) : body_to_tail(c) == '?')
      return game_error(EINVAL);
    row = get_next_row(row, c);
    if (errno != 0)
      return false;
    col = get_next_col(col, c);
    if (errno != 0)
      return false;
    if (row >= game->num_rows || col >= lengths[row])
      return game_error(ERANGE);
  }
  return game_error(ELOOP);
}

/*
  Task 6.1

  Helper function for initialize_snakes.
  Given a snake struct with the tail row and col filled in,
  trace through the board to find the head row and col, and
  fill in the head row and col in the struct.
*/
static void find_head(game_t *game, unsigned int snum) {
  errno = 0;
  snake_t *snake = get_snake(game, snum);
  if (snake == NULL)
    return;
  size_t *lengths = NULL;
  size_t cells = 0;
  if (board_lengths(game, &lengths, &cells)) {
    snake_t result = {.tail_row = snake->tail_row, .tail_col = snake->tail_col};
    if (trace_head(game, &result, lengths, cells)) {
      snake->head_row = result.head_row;
      snake->head_col = result.head_col;
    }
  }
  int error = errno;
  free(lengths);
  errno = error;
}

/* Task 6.2 */
game_t *initialize_snakes(game_t *game) {
  errno = 0;
  size_t *lengths = NULL;
  size_t cells = 0;
  snake_t *snakes = NULL;
  if (!board_lengths(game, &lengths, &cells))
    goto fail;

  unsigned int count = 0;
  for (unsigned int i = 0; i < game->num_rows; ++i) {
    for (size_t j = 0; j < lengths[i]; ++j) {
      if (is_tail(game->board[i][j])) {
        if (count == UINT_MAX) {
          game_error(EOVERFLOW);
          goto fail;
        }
        ++count;
      }
    }
  }

  if (count != 0) {
    size_t capacity = 0;
    snakes = reserve_array(NULL, count, &capacity, sizeof *snakes);
    if (snakes == NULL)
      goto fail;
  }

  unsigned int snum = 0;
  for (unsigned int i = 0; i < game->num_rows; ++i) {
    for (size_t j = 0; j < lengths[i]; ++j) {
      if (is_tail(game->board[i][j])) {
        snakes[snum] = (snake_t){.tail_row = i, .tail_col = (unsigned int)j};
        if (!trace_head(game, &snakes[snum], lengths, cells))
          goto fail;
        ++snum;
      }
    }
  }

  free(game->snakes);
  game->snakes = snakes;
  game->num_snakes = count;
  free(lengths);
  errno = 0;
  return game;

fail: {
    int error = errno;
    free(snakes);
    free(lengths);
    errno = error;
    return NULL;
  }
}
