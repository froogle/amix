// Searching, and picking selections by a pattern.
#include <string.h>

#include "commands.h"
#include "jumps.h"
#include "prompt.h"
#include "search.h"

// How far a search gets before it lets a waiting key go first.
#define SEARCHED_AT_ONCE 400

static Regex *regex; // of the search that goes on, or the last one
static Search search;
static bool is_searching;
static bool is_shown; // what it found is selected

static void stop_searching(void)
{
    selection_free(&search.result);
    regex_free(regex);
    regex = NULL;
    is_searching = is_shown = false;
}

// As Helix does unless told otherwise, capitals count only when you type one.
static bool has_capitals(const char *pattern, long len)
{
    for (long i = 0; i < len; i++) {
        int c = (unsigned char)pattern[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7))
            return true;
    }
    return false;
}

// False when the pattern is wrong; `problem` says why.
static bool start_searching(SearchKind kind, bool extend, const char *pattern, long len, const Selection *from, const char **problem)
{
    stop_searching();
    regex = regex_new(pattern, len, !has_capitals(pattern, len), problem);
    if (!regex)
        return false;
    search_begin(&search, kind, extend, regex, current_text(), from);
    is_searching = true;
    return true;
}

static void search_to_the_end(void)
{
    while (is_searching && !search_continue(&search, SEARCHED_AT_ONCE)) {
    }
    is_searching = false;
}

// ---- With a pattern that is being typed

static struct {
    SearchKind kind;
    bool extend;
    Selection before; // as things were when it began
    long top, left;
} asked;

static void put_back(void)
{
    Selection before;
    ed.view->top = asked.top;
    ed.view->left = asked.left;
    if (selection_copy(&before, &asked.before))
        set_selection(&before);
}

static void show_result(void)
{
    put_back();
    if (search.result.count == 0 && !search.result.failed)
        return;
    is_shown = !search.result.failed;
    set_selection(&search.result);
    search.result = (Selection){0};
    if (!is_shown)
        stop_searching(); // so that Enter tries again, and says what is wrong
    if (asked.kind == FIND_NEXT || asked.kind == FIND_PREVIOUS)
        scroll_to_found(ed.view);
    else
        scroll_to_cursor(ed.view);
}

bool pattern_has_work(void)
{
    return is_searching;
}

bool pattern_work(void)
{
    if (!search_continue(&search, SEARCHED_AT_ONCE))
        return false;
    is_searching = false;
    show_result();
    return true;
}

static void pattern_changed(void)
{
    const char *problem;
    const Buf *line = &prompt.line;
    stop_searching();
    // What the pattern before this found stays until we know better.
    bool can_search = line->len > 0 && start_searching(asked.kind, asked.extend, line->data, line->len, &asked.before, &problem);
    if (can_search)
        pattern_work();
    else
        put_back();
}

static const char *nothing_found(void)
{
    switch (asked.kind) {
    case SELECT_MATCHES:
        return "nothing selected";
    case KEEP_MATCHING:
    case REMOVE_MATCHING:
        return "no selections remaining";
    default:
        return "No more matches";
    }
}

static void use_pattern(const char *pattern, long len)
{
    const char *problem;
    // It may have begun while the pattern was typed.
    bool has_begun = regex != NULL;
    if (!has_begun && !start_searching(asked.kind, asked.extend, pattern, len, &asked.before, &problem)) {
        put_back();
        show_error("Bad pattern: %s", problem);
        return;
    }
    if (asked.kind == FIND_NEXT || asked.kind == FIND_PREVIOUS)
        ed.search_register = prompt.history;
    save_jump_from(&asked.before);
    if (is_shown)
        return;
    search_to_the_end();
    bool found = search.result.count > 0 || search.result.failed;
    show_result();
    if (!found)
        show_error("%s", nothing_found());
}

static void pattern_closed(bool entered)
{
    const Values *old = entered ? values_in_register(prompt.history) : NULL;
    long len = 0;
    const char *last = old && values_count(old) > 0 ? values_get(old, 0, &len) : "";
    const Buf *line = &prompt.line;
    bool is_new = line->len > 0 && !(len == line->len && memcmp(last, line->data, len) == 0);
    if (!entered) {
        put_back();
    } else if (is_new) {
        if (!register_push(prompt.history, line->data, line->len))
            show_error("%s", register_problem());
        use_pattern(line->data, line->len);
    } else if (len > 0) {
        use_pattern(last, len);
    }
    stop_searching();
    selection_free(&asked.before);
}

static void ask_for_pattern(const char *label, SearchKind kind)
{
    int history = ed.chosen_register ? ed.chosen_register : SEARCH_REGISTER;
    if (!selection_copy(&asked.before, &ed.view->selection)) {
        show_error("Out of memory");
        return;
    }
    asked.kind = kind;
    asked.extend = is_extending();
    asked.top = ed.view->top;
    asked.left = ed.view->left;
    prompt_open(label, history, pattern_changed, pattern_closed);
}

void search_forward(void)
{
    ask_for_pattern("search:", FIND_NEXT);
}

void search_backward(void)
{
    ask_for_pattern("search:", FIND_PREVIOUS);
}

void select_matches(void)
{
    ask_for_pattern("select:", SELECT_MATCHES);
}

void split_on_matches(void)
{
    ask_for_pattern("split:", SPLIT_ON_MATCHES);
}

void keep_matching_selections(void)
{
    ask_for_pattern("keep:", KEEP_MATCHING);
}

void remove_matching_selections(void)
{
    ask_for_pattern("remove:", REMOVE_MATCHING);
}

// ---- With the last pattern

static void search_again(SearchKind kind)
{
    const Values *values = values_in_register(ed.chosen_register ? ed.chosen_register : ed.search_register);
    long len;
    if (values_count(values) == 0)
        return;
    const char *pattern = values_get(values, 0, &len), *problem;
    if (!start_searching(kind, is_extending(), pattern, len, &ed.view->selection, &problem)) {
        show_error("Bad pattern: %s", problem);
        return;
    }
    // Going round and round in the file leads to the same places, so a big
    // count only needs what is left after whole rounds.
    Range seen = selection_primary(&ed.view->selection);
    long since_seen = 0, next_to_keep = 1;
    for (long count = repeat_count(); count > 0; count--) {
        search_to_the_end();
        bool found = search.result.count > 0 || search.result.failed;
        if (!found) {
            show_error("No more matches");
            break;
        }
        if (search.wrapped)
            show_status("Wrapped around document");
        set_selection(&search.result);
        search.result = (Selection){0};
        Range now = selection_primary(&ed.view->selection);
        since_seen++;
        if (now.anchor == seen.anchor && now.head == seen.head) {
            count = (count - 1) % since_seen + 1;
        } else if (since_seen == next_to_keep) {
            seen = now;
            since_seen = 0;
            next_to_keep *= 2;
        }
        search_begin(&search, kind, is_extending(), regex, current_text(), &ed.view->selection);
        is_searching = true;
    }
    stop_searching();
    scroll_to_found(ed.view);
}

void search_next(void)
{
    search_again(FIND_NEXT);
}

void search_previous(void)
{
    search_again(FIND_PREVIOUS);
}

// ---- With what is selected

static bool is_word_at(long pos)
{
    return char_kind(text_at(current_text(), pos)) == CHAR_WORD;
}

static void add_as_pattern(Buf *to, Range r, bool whole_words)
{
    long from = range_from(r), end = range_to(r);
    if (whole_words && is_word_at(from) && !is_word_at(from - 1))
        buf_add_string(to, "\\b");
    for (long pos = from; pos < end; pos++) {
        int c = text_at(current_text(), pos);
        if (strchr("\\.+*?()|[]{}^$#&-~", c))
            buf_add_char(to, '\\');
        buf_add_char(to, c);
    }
    if (whole_words && end > from && is_word_at(end - 1) && !is_word_at(end))
        buf_add_string(to, "\\b");
}

static bool is_among(const Values *values, const Buf *text)
{
    for (long i = 0; i < values_count(values); i++) {
        long len;
        const char *value = values_get(values, i, &len);
        if (len == text->len && memcmp(value, buf_string((Buf *)text), len) == 0)
            return true;
    }
    return false;
}

static void use_selected(bool whole_words)
{
    const Selection *s = &ed.view->selection;
    int name = ed.chosen_register ? ed.chosen_register : SEARCH_REGISTER;
    Values patterns = {0};
    Buf all = {0};
    bool too_big = false;
    for (long i = 0; i < s->count && !too_big; i++) {
        Buf one = {0};
        too_big = range_to(s->ranges[i]) - range_from(s->ranges[i]) > MAX_REGEX_SIZE;
        if (!too_big)
            add_as_pattern(&one, s->ranges[i], whole_words);
        if (!is_among(&patterns, &one)) {
            values_add(&patterns, buf_string(&one), one.len);
            if (i > 0)
                buf_add_char(&all, '|');
            buf_add(&all, buf_string(&one), one.len);
        }
        all.failed = all.failed || one.failed || patterns.text.failed || patterns.ends.failed;
        too_big = too_big || all.len > 2 * MAX_REGEX_SIZE;
        buf_free(&one);
    }
    if (too_big) {
        show_error("Too much is selected to search for");
    } else if (all.failed || !register_push(name, all.data, all.len)) {
        show_error("Out of memory");
    } else {
        ed.search_register = name;
        show_status("register '%c' set to '%s'", name, buf_string(&all));
    }
    values_free(&patterns);
    buf_free(&all);
}

void search_selected_words(void)
{
    use_selected(true);
}

void search_selected(void)
{
    use_selected(false);
}
