#include "picker.h"

#include <string.h>

#include "commands.h"
#include "matching.h"
#include "prompt.h"

#define MOST_ITEMS 30000
#define FILTERED_AT_ONCE 20
// What is done while a key waits, so that a short list is right at once.
#define FILTERED_WITH_KEY 200

typedef struct {
    long name, more; // where they start in `texts`
    long line;
    const void *what;
} Item;

Picker picker;
static Buf items, texts;
// The numbers of the items that fit, for each way to fit, the best way first.
#define WAYS 3
static Buf fits[WAYS];
static long filtered;  // how many items were looked at for these
static bool is_finding; // the kind has more to list
static bool is_new_pattern; // nobody looked for it yet
static bool has_failed; // there was no memory
static long chosen_before;  // to get back to once there are so many, or 0
static Buf typed;       // as it was when the picker was closed
static long drawn_count; // how many fitted when the window was last drawn

static bool is_filtering(void)
{
    return filtered < picker.count;
}

bool picker_is_looking(void)
{
    return !has_failed && (is_filtering() || is_finding);
}

// ---- The list

static void empty_list(void)
{
    buf_free(&items);
    buf_free(&texts);
    for (int i = 0; i < WAYS; i++)
        buf_free(&fits[i]);
    picker.count = picker.fitting = picker.chosen = filtered = drawn_count = 0;
    picker.name_width = picker.more_width = 0;
    has_failed = is_new_pattern = false;
    chosen_before = 0;
}

bool picker_add(const char *name, const char *more, long line, const void *what)
{
    if (picker.count == MOST_ITEMS) {
        show_error("Only the first %d are listed", MOST_ITEMS);
        return false;
    }
    long len = strlen(name);
    Item item = {texts.len, texts.len + len + 1, line, what};
    if (!buf_reserve(&items, sizeof item) || !buf_reserve(&texts, len + strlen(more) + 2)) {
        has_failed = true;
        return false;
    }
    buf_add(&texts, name, len + 1);
    buf_add(&texts, more, strlen(more) + 1);
    buf_add(&items, &item, sizeof item);
    picker.count++;
    if (len > picker.name_width)
        picker.name_width = len;
    if ((long)strlen(more) > picker.more_width)
        picker.more_width = strlen(more);
    return true;
}

static PickerItem item_at(long number)
{
    const Item *item = (const Item *)items.data + number;
    return (PickerItem){texts.data + item->name, texts.data + item->more, item->line, item->what};
}

static long count_in(const Buf *way)
{
    return way->len / (long)sizeof(unsigned short);
}

PickerItem picker_item(long number)
{
    int way = 0;
    while (number >= count_in(&fits[way]))
        number -= count_in(&fits[way++]);
    return item_at(((const unsigned short *)fits[way].data)[number]);
}

// ---- Which of them fit

static bool is_in_word(char c)
{
    return char_kind((unsigned char)c) == CHAR_WORD;
}

// At the start of a word is better than inside one: main.c is rather
// src/main.c than src/domain.c.
static int way_to_fit(const char *name, const char *word)
{
    Match match = match_name(name, word);
    if (match == STARTS_WITH_IT)
        return 0;
    for (const char *at = name; match == HAS_IT && *at; at++)
        if (!is_in_word(at[0]) && starts_with(at + 1, word))
            return 0;
    return match == HAS_IT ? 1 : match == HAS_ITS_LETTERS ? 2 : WAYS;
}

// Words with blanks between may come in any order. The worst one counts.
static int way_all_fit(const char *name, char *words)
{
    int worst = 0;
    for (char *word = words; *word && worst < WAYS;) {
        char *end = word + strcspn(word, " "), after = *end;
        *end = '\0';
        int way = end > word ? way_to_fit(name, word) : 0;
        *end = after;
        worst = way > worst ? way : worst;
        word = after ? end + 1 : end;
    }
    return worst;
}

static void filter_one(char *words)
{
    unsigned short number = filtered++;
    int way = way_all_fit(item_at(number).name, words);
    if (way == WAYS)
        return;
    long place = 0;
    for (int i = 0; i <= way; i++)
        place += count_in(&fits[i]);
    buf_add(&fits[way], &number, sizeof number);
    has_failed |= fits[way].failed;
    if (has_failed)
        return;
    picker.fitting++;
    // The one that was chosen stays that, unless it is just the first.
    if (picker.chosen > 0 && place <= picker.chosen)
        picker.chosen++;
}

static void filter_some(long most)
{
    static char none[1];
    bool picks = !picker.kind->search && *buf_string(&prompt.line);
    char *words = picks ? prompt.line.data : none;
    for (; most > 0 && is_filtering() && !has_failed; most--)
        filter_one(words);
}

static void filter_again(void)
{
    for (int i = 0; i < WAYS; i++)
        buf_clear(&fits[i]);
    picker.fitting = picker.chosen = filtered = chosen_before = 0;
    filter_some(FILTERED_WITH_KEY);
    drawn_count = picker.fitting; // as it is drawn after any key
}

static void choose(long number)
{
    if (picker.fitting == 0)
        return;
    long last = picker.fitting - 1;
    picker.chosen = number < 0 ? 0 : number > last ? last : number;
}

// ---- Beside the list

bool picker_shows_preview(void)
{
    return picker.kind->place && !picker.hides_preview && ed.width >= 72;
}

static void show_chosen(void)
{
    if (!picker.is_open)
        return;
    if (!picker_shows_preview() || picker.fitting == 0) {
        preview_drop();
        return;
    }
    PickerItem item = picker_item(picker.chosen);
    preview_show(picker.kind->place(&item));
    // The rest may be over by now, and this one needs it too.
    if (preview_waits_for_rest() && ed.ticks_rested == TICKS_BEFORE_HINTS)
        ed.ticks_rested = 0;
}

void picker_resized(void)
{
    show_chosen();
}

bool picker_waits_for_rest(void)
{
    return picker.is_open && (is_new_pattern || preview_waits_for_rest());
}

static void search(void)
{
    is_new_pattern = false;
    is_finding = picker.kind->search(buf_string(&prompt.line));
}

void picker_rested(void)
{
    if (is_new_pattern)
        search();
    else
        preview_start();
}

// ---- Opening and closing

static void closed(bool entered)
{
    (void)entered;
    picker.is_open = false;
    if (chosen_before > 0)
        picker.chosen = chosen_before; // it never got back there
    preview_drop();
    if (picker.kind->pause)
        picker.kind->pause();
    buf_clear(&typed);
    buf_add(&typed, prompt.line.data, prompt.line.len);
}

static void typed_changed(void)
{
    if (picker.kind->search) {
        empty_list();
        picker.kind->free();
        is_finding = false;
        is_new_pattern = prompt.line.len > 0;
    } else {
        filter_again();
    }
    show_chosen();
}

static void open_window(void)
{
    picker.is_open = true;
    prompt_open("", SEARCH_REGISTER, typed_changed, closed);
}

static void say_if_failed(void)
{
    if (has_failed)
        show_error("Out of memory");
}

void picker_free(void)
{
    if (picker.kind && picker.kind->free)
        picker.kind->free();
    empty_list();
    buf_free(&typed);
    picker = (Picker){0};
}

// Lists all again. False when there is nothing to show.
static bool fill(void)
{
    empty_list();
    picker.heading = NULL;
    bool started = picker.kind->start();
    is_finding = started && picker.kind->work && !picker.kind->search;
    say_if_failed();
    return started && !has_failed;
}

void picker_open(const PickerKind *kind)
{
    bool hides_preview = picker.hides_preview;
    picker_close();
    picker_free();
    picker.kind = kind;
    picker.hides_preview = hides_preview;
    if (!fill()) {
        picker_free();
        return;
    }
    open_window();
    typed_changed();
}

// As soon as there are so many again.
static void go_back_to(long number)
{
    bool is_there = picker.fitting > number || !picker_is_looking();
    if (is_there)
        choose(number);
    chosen_before = is_there ? 0 : number;
}

void picker_open_last(void)
{
    if (!picker.kind) {
        show_error("no last picker");
        return;
    }
    long chosen = picker.chosen;
    // What took long to find is still here. The others may have changed.
    if (!picker.kind->is_kept && !fill())
        return;
    open_window();
    prompt_show_line(&typed);
    if (!picker.kind->is_kept)
        filter_again();
    go_back_to(chosen);
    show_chosen();
}

void picker_close(void)
{
    if (picker.is_open)
        prompt_cancel();
}

// ---- Work that can wait

bool picker_has_work(void)
{
    return picker.is_open && (picker_is_looking() || (preview_has_work() && picker_shows_preview()));
}

static bool find_more(void)
{
    if (!is_filtering() && is_finding)
        is_finding = picker.kind->work();
    filter_some(FILTERED_AT_ONCE);
    if (has_failed) {
        is_finding = false;
        say_if_failed();
    }
    if (chosen_before > 0)
        go_back_to(chosen_before);
    show_chosen();
    // Drawing takes far longer than this. So it waits until there are more on
    // the page, or twice as many below it.
    bool is_done = !picker_has_work();
    bool has_more = picker.fitting > drawn_count;
    bool is_worth_it = drawn_count < picker_rows() || picker.fitting >= 2 * drawn_count;
    if (!is_done && !(has_more && is_worth_it))
        return false;
    drawn_count = picker.fitting;
    return true;
}

bool picker_work(void)
{
    if (preview_has_work())
        return preview_work();
    return find_more();
}

// ---- Keys

int picker_rows(void)
{
    int rows = ed.height - 5 - (picker.heading ? 1 : 0); // the frame, the line above the list and the messages
    return rows > 1 ? rows : 1;
}

static void step(int by)
{
    if (picker.fitting > 0)
        picker.chosen = (picker.chosen + by + picker.fitting) % picker.fitting;
}

// The pattern becomes the newest of the search register. For Enter with none
// typed, look for the last one. False when that is all.
static bool take_pattern(void)
{
    bool is_typed = prompt.line.len > 0;
    Buf pattern = {0};
    if (prompt_take_entered(&pattern)) {
        ed.search_register = SEARCH_REGISTER;
        if (!is_typed)
            prompt_show_line(&pattern);
        if (!is_typed || is_new_pattern)
            search();
    }
    buf_free(&pattern);
    return is_typed;
}

static void use_chosen(PickedUse use, bool stays_open)
{
    if (picker.kind->search && !take_pattern())
        return;
    // For Enter typed ahead: the list may only just have begun.
    while (!has_failed && (is_filtering() || (is_finding && picker.fitting == 0)) && !platform_escape_is_waiting())
        find_more();
    if (picker.fitting == 0) {
        picker_close();
        return;
    }
    const PickerKind *kind = picker.kind;
    PickerItem item = picker_item(picker.chosen);
    preview_drop();
    if (!stays_open)
        picker_close();
    kind->use(&item, use);
    // It may have opened another, or none.
    bool is_still_open = picker.is_open && picker.kind == kind;
    if (!is_still_open || kind->work)
        return;
    // Using it may have changed what there is.
    long chosen = picker.chosen;
    if (fill()) {
        filter_again();
        go_back_to(chosen);
    }
}

// Keys typed ahead are meant for the list as it will be.
static void catch_up(void)
{
    while ((chosen_before > 0 || picker.kind->is_soon_done) && picker_is_looking() && !platform_escape_is_waiting())
        find_more();
    chosen_before = 0;
}

static bool uses_list(int key)
{
    static const int keys[] = {KEY_ENTER, ALT(KEY_ENTER), CTRL('s'), CTRL('v'), KEY_UP, CTRL('p'), KEY_SHIFT | KEY_TAB, KEY_DOWN, CTRL('n'), KEY_TAB,
        KEY_PAGE_UP, CTRL('u'), KEY_PAGE_DOWN, CTRL('d'), KEY_HOME, KEY_END};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        if (key == keys[i])
            return true;
    return false;
}

void picker_key(int key)
{
    if (uses_list(key))
        catch_up();
    switch (key) {
    case KEY_ESC:
    case CTRL('c'):
        picker_close();
        return;
    case KEY_ENTER:
        use_chosen(OPEN_HERE, false);
        return;
    case ALT(KEY_ENTER):
        use_chosen(OPEN_HERE, picker.kind->place != NULL);
        break;
    case CTRL('s'):
        use_chosen(OPEN_BELOW, false);
        return;
    case CTRL('v'):
        use_chosen(OPEN_BESIDE, false);
        return;
    case CTRL('t'):
        picker.hides_preview = !picker.hides_preview;
        break;
    case KEY_UP:
    case CTRL('p'):
    case KEY_SHIFT | KEY_TAB:
        step(-1);
        break;
    case KEY_DOWN:
    case CTRL('n'):
    case KEY_TAB:
        step(1);
        break;
    case KEY_PAGE_UP:
    case CTRL('u'):
        choose(picker.chosen - picker_rows());
        break;
    case KEY_PAGE_DOWN:
    case CTRL('d'):
        choose(picker.chosen + picker_rows());
        break;
    case KEY_HOME:
        choose(0);
        break;
    case KEY_END:
        choose(picker.fitting - 1);
        break;
    default:
        prompt_key(key);
    }
    show_chosen();
}
