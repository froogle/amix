// Every command a key can run. Each works on the focused view.
#ifndef COMMANDS_H
#define COMMANDS_H

#include "editor.h"
#include "regex.h"
#include "registers.h"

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
void repeat_last_motion(void);
void goto_line_start(void);
void goto_line_end(void);
void goto_first_nonblank(void);
void goto_column(void);
void goto_line(void);
void go_to_line_number(long number);
void goto_file_start(void);
void goto_last_line(void);
void goto_last_change(void);
void goto_word(void);
void goto_window_top(void);
void goto_window_center(void);
void goto_window_bottom(void);
void align_view_top(void);
void align_view_center(void);
void align_view_bottom(void);
void align_view_middle(void);
void scroll_up(void);
void scroll_down(void);
void page_up(void);
void page_down(void);
void half_page_up(void);
void half_page_down(void);
// Scroll, and move the cursor only as far as it takes to stay in view.
void scroll_rows(long rows);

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
// What a register holds. A few are worked out from the buffer when asked for.
const Values *values_in_register(int name);
void yank(void);
void yank_to_clipboard(void);
void yank_main_to_clipboard(void);
void paste_clipboard_after(void);
void paste_clipboard_before(void);
void replace_with_clipboard(void);
void delete_selection(void);
void delete_selection_quietly(void);
void change_selection(void);
void change_selection_quietly(void);
void replace_with_char(void);
void replace_with_yanked(void);
void paste_after(void);
void paste_before(void);
// Give each range new text made from its old text, and select the result. An
// empty range stays as it is.
void rewrite_ranges(bool (*rewrite)(const char *old, long len, Buf *to));
int lower_case(int c);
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
void toggle_line_comments(void);
void toggle_block_comments(void);
void undo(void);
void redo(void);
void earlier(void);
void later(void);

// ---- commands_insert.c
void insert_before(void);
void insert_after(void);
void insert_at_line_start(void);
void insert_at_line_end(void);
void open_lines(bool below, bool continue_comments);
void open_below(void);
void open_above(void);
void leave_insert_mode(void);
void repeat_last_insert(void);
void record_macro(void);
void replay_macro(void);

// ---- typed.c
void type_command(void);
// Run the one with this name, or have its words typed if it needs any.
void run_or_type_command(const char *name);

// ---- commands_files.c
// Show this file, at the line and column in name:12:3 when it has them. False,
// after a message, when it can't be opened.
bool open_place(const char *name);
void goto_file(void);
void goto_file_below(void);
void goto_file_beside(void);

// ---- commands_pick.c
void pick_file(void);
void pick_file_in(const char *folder);
void explore_folder(void);
void explore_folder_of_buffer(void);
void pick_buffer(void);
void pick_symbol(void);
void pick_jump(void);
void search_all_files(void);
void free_pickers(void);

// ---- commands_palette.c
void pick_command(void);

// ---- commands_search.c
void search_forward(void);
void search_backward(void);
void search_next(void);
void search_previous(void);
void search_selected_words(void);
void search_selected(void);
void select_matches(void);
void split_on_matches(void);
void keep_matching_selections(void);
void remove_matching_selections(void);
// NULL when it is wrong, and `problem` says why. For the caller to free.
Regex *pattern_as_typed(const char *pattern, long len, const char **problem);
// Showing what a pattern finds while it is being typed.
bool pattern_has_work(void);
// True when the window may look different now.
bool pattern_work(void);

// ---- commands_match.c
void match_brackets(void);
void surround_add(void);
void surround_replace(void);
void surround_delete(void);
void select_around(void);
void select_inside(void);
void goto_next_paragraph(void);
void goto_previous_paragraph(void);
void goto_next_function(void);
void goto_next_class(void);
void goto_next_argument(void);
void goto_next_comment(void);
void goto_next_test(void);
void goto_next_entry(void);
void goto_previous_function(void);
void goto_previous_class(void);
void goto_previous_argument(void);
void goto_previous_comment(void);
void goto_previous_test(void);
void goto_previous_entry(void);
void add_line_above(void);
void add_line_below(void);

// ---- commands_shell.c
void pipe_selections(void);
void pipe_selections_to(void);
void insert_command_output(void);
void append_command_output(void);
void keep_with_command(void);

// ---- commands_window.c
void split_below(void);
void split_right(void);
void split_below_with_scratch(void);
void split_right_with_scratch(void);
void focus_next_split(void);
void focus_left(void);
void focus_right(void);
void focus_above(void);
void focus_below(void);
void swap_left(void);
void swap_right(void);
void swap_above(void);
void swap_below(void);
void transpose(void);
void close_window(void);
void close_other_windows(void);
void goto_next_buffer(void);
void goto_previous_buffer(void);
void save_selection(void);
void jump_backward(void);
void jump_forward(void);
void goto_last_accessed_file(void);
void goto_last_modified_file(void);

#endif
