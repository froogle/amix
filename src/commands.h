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

// ---- commands_change.c
void select_register(void);
void use_register(int key);
void yank(void);
void delete_selection(void);
void delete_selection_quietly(void);
void change_selection(void);
void change_selection_quietly(void);
void replace_with_char(void);
void replace_with_yanked(void);
void paste_after(void);
void paste_before(void);
void switch_case(void);
void make_lowercase(void);
void make_uppercase(void);
void join_lines(void);
void join_lines_and_select(void);
void indent_lines(void);
void unindent_lines(void);
void increment(void);
void decrement(void);
void align_selections(void);
void rotate_contents_forward(void);
void rotate_contents_backward(void);
void toggle_comments(void);
void undo(void);
void redo(void);
void earlier(void);
void later(void);

// ---- commands_insert.c
void insert_before(void);
void insert_after(void);
void insert_at_line_start(void);
void insert_at_line_end(void);
void open_below(void);
void open_above(void);
void leave_insert_mode(void);
void repeat_last_insert(void);
void record_macro(void);
void replay_macro(void);

#endif
