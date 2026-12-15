#include <stdbool.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asserts.h"
// Necessary due to static functions in game.c
#include "game.c"

/* Look at asserts.c for some helpful assert functions */

int greater_than_forty_two(int x) { return x > 42; }

bool is_vowel(char c) {
  char *vowels = "aeiouAEIOU";
  for (size_t i = 0; i < strlen(vowels); i++) {
    if (c == vowels[i]) {
      return true;
    }
  }
  return false;
}

/*
  Example 1: Returns true if all test cases pass. False otherwise.
    The function greater_than_forty_two(int x) will return true if x > 42. False otherwise.
    Note: This test is NOT comprehensive
*/
bool test_greater_than_forty_two() {
  int testcase_1 = 42;
  bool output_1 = greater_than_forty_two(testcase_1);
  if (!assert_false("output_1", output_1)) {
    return false;
  }

  int testcase_2 = -42;
  bool output_2 = greater_than_forty_two(testcase_2);
  if (!assert_false("output_2", output_2)) {
    return false;
  }

  int testcase_3 = 4242;
  bool output_3 = greater_than_forty_two(testcase_3);
  if (!assert_true("output_3", output_3)) {
    return false;
  }

  return true;
}

/*
  Example 2: Returns true if all test cases pass. False otherwise.
    The function is_vowel(char c) will return true if c is a vowel (i.e. c is a,e,i,o,u)
    and returns false otherwise
    Note: This test is NOT comprehensive
*/
bool test_is_vowel() {
  char testcase_1 = 'a';
  bool output_1 = is_vowel(testcase_1);
  if (!assert_true("output_1", output_1)) {
    return false;
  }

  char testcase_2 = 'e';
  bool output_2 = is_vowel(testcase_2);
  if (!assert_true("output_2", output_2)) {
    return false;
  }

  char testcase_3 = 'i';
  bool output_3 = is_vowel(testcase_3);
  if (!assert_true("output_3", output_3)) {
    return false;
  }

  char testcase_4 = 'o';
  bool output_4 = is_vowel(testcase_4);
  if (!assert_true("output_4", output_4)) {
    return false;
  }

  char testcase_5 = 'u';
  bool output_5 = is_vowel(testcase_5);
  if (!assert_true("output_5", output_5)) {
    return false;
  }

  char testcase_6 = 'k';
  bool output_6 = is_vowel(testcase_6);
  if (!assert_false("output_6", output_6)) {
    return false;
  }

  return true;
}

/* Task 4.1 */

/* Check both membership and rejection across every value representable by char. */
static bool check_character_set(const char *name, bool (*predicate)(char),
                                const char *members) {
  for (int value = CHAR_MIN; value <= CHAR_MAX; ++value) {
    char c = (char)value;
    /* strchr also finds a string's terminating NUL, which is not a member. */
    bool expected = c != '\0' && strchr(members, c) != NULL;
    char message[80];
    snprintf(message, sizeof message, "%s(character %d)", name, value);
    if (!assert_equals_bool(message, expected, predicate(c)))
      return false;
  }
  return true;
}

/* Only the documented input characters have defined conversion results. */
static bool check_character_mapping(const char *name, char (*convert)(char),
                                    const char *inputs, const char *outputs) {
  for (size_t i = 0; inputs[i] != '\0'; ++i) {
    char message[80];
    snprintf(message, sizeof message, "%s('%c')", name, inputs[i]);
    if (!assert_equals_char(message, outputs[i], convert(inputs[i])))
      return false;
  }
  return true;
}

static bool check_coordinate_step(const char *name,
                                  unsigned int (*step)(unsigned int, char),
                                  const char *increases, const char *decreases) {
  const unsigned int positions[] = {0, 1, 17, UINT_MAX - 1, UINT_MAX};

  for (size_t i = 0; i < sizeof positions / sizeof *positions; ++i) {
    for (int value = CHAR_MIN; value <= CHAR_MAX; ++value) {
      char c = (char)value;
      bool increase = c != '\0' && strchr(increases, c) != NULL;
      bool decrease = c != '\0' && strchr(decreases, c) != NULL;
      unsigned int expected = positions[i];
      int expected_error = 0;

      if ((increase && positions[i] == UINT_MAX) ||
          (decrease && positions[i] == 0)) {
        /* game.c rejects overflow/underflow and preserves the coordinate. */
        expected_error = ERANGE;
      } else if (increase) {
        expected = positions[i] + 1;
      } else if (decrease) {
        expected = positions[i] - 1;
      }

      errno = 0;
      unsigned int actual = step(positions[i], c);
      int actual_error = errno;
      char message[100];
      snprintf(message, sizeof message, "%s(%u, character %d)", name,
               positions[i], value);
      if (!assert_equals_unsigned_int(message, expected, actual))
        return false;
      snprintf(message, sizeof message, "%s(%u, character %d) errno", name,
               positions[i], value);
      if (!assert_equals_int(message, expected_error, actual_error))
        return false;
    }
  }
  return true;
}

bool test_is_tail(void) {
  return check_character_set("is_tail", is_tail, "wasd");
}

bool test_is_head(void) {
  return check_character_set("is_head", is_head, "WASDx");
}

bool test_is_snake(void) {
  return check_character_set("is_snake", is_snake, "wasd^<v>WASDx");
}

bool test_body_to_tail(void) {
  return check_character_mapping("body_to_tail", body_to_tail, "^<v>", "wasd");
}

bool test_head_to_body(void) {
  return check_character_mapping("head_to_body", head_to_body, "WASD", "^<v>");
}

bool test_get_next_row(void) {
  return check_coordinate_step("get_next_row", get_next_row, "vsS", "^wW");
}

bool test_get_next_col(void) {
  return check_coordinate_step("get_next_col", get_next_col, ">dD", "<aA");
}

bool test_customs() {
  if (!test_greater_than_forty_two()) {
    printf("%s\n", "test_greater_than_forty_two failed.");
    return false;
  }
  if (!test_is_vowel()) {
    printf("%s\n", "test_is_vowel failed.");
    return false;
  }
  if (!test_is_tail()) {
    printf("%s\n", "test_is_tail failed");
    return false;
  }
  if (!test_is_head()) {
    printf("%s\n", "test_is_head failed");
    return false;
  }
  if (!test_is_snake()) {
    printf("%s\n", "test_is_snake failed");
    return false;
  }
  if (!test_body_to_tail()) {
    printf("%s\n", "test_body_to_tail failed");
    return false;
  }
  if (!test_head_to_body()) {
    printf("%s\n", "test_head_to_body failed");
    return false;
  }
  if (!test_get_next_row()) {
    printf("%s\n", "test_get_next_row failed");
    return false;
  }
  if (!test_get_next_col()) {
    printf("%s\n", "test_get_next_col failed");
    return false;
  }
  return true;
}

int main(void) {
  init_colors();

  if (!test_and_print("custom", test_customs)) {
    return 1;
  }

  return 0;
}
