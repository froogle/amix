// Every command a key can run. Each works on the focused view.
#ifndef COMMANDS_H
#define COMMANDS_H

#include "editor.h"

extern const Keymap normal_keys;

// ---- commands_move.c
void move_left(void);
void move_right(void);
void move_down(void);
void move_up(void);
void move_line_down(void);
void move_line_up(void);
void next_word_start(void);
void next_word_end(void);
void prev_word_start(void);
void next_big_word_start(void);
void next_big_word_end(void);
void prev_big_word_start(void);
void find_next_char(void);
void find_prev_char(void);
void till_next_char(void);
void till_prev_char(void);
void repeat_last_find(void);
void goto_line_start(void);
void goto_line_end(void);
void goto_first_nonblank(void);
void goto_column(void);
void goto_line(void);
void goto_file_start(void);
void goto_last_line(void);
void goto_window_top(void);
void goto_window_center(void);
void goto_window_bottom(void);
void page_up(void);
void page_down(void);
void half_page_up(void);
void half_page_down(void);

// ---- commands_select.c
void enter_select_mode(void);
void exit_select_mode(void);
void extend_line_below(void);
void extend_to_line_bounds(void);
void shrink_to_line_bounds(void);
void collapse_selection(void);
void flip_selections(void);
void ensure_forward(void);
void select_all(void);
void keep_primary_selection(void);
void remove_primary_selection(void);
void rotate_selections_forward(void);
void rotate_selections_backward(void);
void copy_selection_below(void);
void copy_selection_above(void);
void split_selection_on_newline(void);
void merge_selections(void);
void merge_touching_selections(void);
void trim_selections(void);

#endif
