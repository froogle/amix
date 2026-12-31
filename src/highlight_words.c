#include "highlight_words.h"

#include <string.h>

#define UP (LETTER | UPPER)
#define END (ENDS_WORD | ENDS_SENTENCE)
#define BLANK (SPACE | ENDS_WORD)
#define TEN(kind) kind, kind, kind, kind, kind, kind, kind, kind, kind, kind

const unsigned char char_kinds[256] = {
    ['\t'] = BLANK, ['\n'] = BLANK, ['\v'] = BLANK, ['\f'] = BLANK, ['\r'] = BLANK, [' '] = BLANK,
    ['.'] = END, [','] = END, [':'] = END, [';'] = END, ['!'] = END, ['?'] = END, ['\\'] = END, ['\''] = END,
    ['"'] = END, ['`'] = END, ['}'] = END, [']'] = END, [')'] = END, ['>'] = END,
    ['/'] = ENDS_WORD, ['<'] = ENDS_WORD, ['('] = ENDS_WORD, ['['] = ENDS_WORD, ['{'] = ENDS_WORD, ['-'] = ENDS_WORD,
    ['0'] = TEN(DIGIT | HEX),
    ['A'] = UP | HEX, UP | HEX, UP | HEX, UP | HEX, UP | HEX, UP | HEX, TEN(UP), TEN(UP),
    ['_'] = LETTER,
    ['a'] = LETTER | HEX, LETTER | HEX, LETTER | HEX, LETTER | HEX, LETTER | HEX, LETTER | HEX, TEN(LETTER), TEN(LETTER),
    // Every byte of a letter outside ASCII, in UTF-8 as well as Latin-1.
    [128 ... 255] = LETTER,
};

// ---- Words

static int place_of(const char *word, int len)
{
    unsigned hash = len;
    for (int i = 0; i < len; i++)
        hash = (hash << 2) + hash + (unsigned char)word[i];
    return hash & 511;
}

static void fill_table(WordList *list)
{
    for (int i = 0; i < list->count; i++) {
        int at = place_of(list->words[i].word, strlen(list->words[i].word));
        while (list->table[at])
            at = (at + 1) & 511;
        list->table[at] = i + 1;
    }
    list->is_ready = true;
}

static bool is_word(const char *known, const char *word, int len)
{
    for (int i = 0; i < len; i++)
        if (known[i] != word[i])
            return false;
    return known[len] == '\0';
}

const Word *find_word(WordList *list, const char *word, int len)
{
    if (!list->is_ready)
        fill_table(list);
    for (int at = place_of(word, len); list->table[at]; at = (at + 1) & 511) {
        const Word *found = &list->words[list->table[at] - 1];
        if (is_word(found->word, word, len))
            return found;
    }
    return NULL;
}

void paint(unsigned char *styles, int from, int to, int style)
{
    for (int i = from; i < to; i++)
        styles[i] = style;
}

bool is_all_capitals(const char *word, int len)
{
    if (!IS(word[0], UPPER))
        return false;
    for (int i = 1; i < len; i++)
        if (!IS(word[i], UPPER | DIGIT) && word[i] != '_')
            return false;
    return true;
}

// ---- Comments

static const Word marks[] = {
    {"HINT", SYN_HINT, 0}, {"MARK", SYN_HINT, 0}, {"PASSED", SYN_HINT, 0}, {"STUB", SYN_HINT, 0}, {"MOCK", SYN_HINT, 0},
    {"INFO", SYN_INFO, 0}, {"NOTE", SYN_INFO, 0}, {"TODO", SYN_INFO, 0}, {"PERF", SYN_INFO, 0},
    {"OPTIMIZE", SYN_INFO, 0}, {"PERFORMANCE", SYN_INFO, 0}, {"QUESTION", SYN_INFO, 0}, {"ASK", SYN_INFO, 0},
    {"HACK", SYN_WARNING, 0}, {"WARN", SYN_WARNING, 0}, {"WARNING", SYN_WARNING, 0}, {"TEST", SYN_WARNING, 0},
    {"TEMP", SYN_WARNING, 0},
    {"BUG", UI_ERROR, 0}, {"FIXME", UI_ERROR, 0}, {"ISSUE", UI_ERROR, 0}, {"XXX", UI_ERROR, 0}, {"FIX", UI_ERROR, 0},
    {"SAFETY", UI_ERROR, 0}, {"FIXIT", UI_ERROR, 0}, {"FAILED", UI_ERROR, 0}, {"DEBUG", UI_ERROR, 0},
    {"INVARIANT", UI_ERROR, 0}, {"COMPLIANCE", UI_ERROR, 0},
};
static WordList mark_list = {marks, sizeof marks / sizeof *marks, {0}, false};

static bool starts_with(const char *line, int at, int to, const char *start)
{
    int len = strlen(start);
    return to - at >= len && memcmp(line + at, start, len) == 0;
}

// Where the link that starts here ends, or `at` when there is none. The dot or
// bracket after a link isn't part of it.
static int end_of_link(const char *line, int at, int to)
{
    int from = at;
    if (starts_with(line, at, to, "http://"))
        from += 7;
    else if (starts_with(line, at, to, "https://"))
        from += 8;
    int end = from;
    while (end < to && !IS(line[end], SPACE)) {
        if (!IS(line[end], ENDS_SENTENCE))
            end++;
        else if (end + 1 < to && !IS(line[end + 1], SPACE | ENDS_SENTENCE))
            end += 2;
        else
            break;
    }
    return end > from && from > at ? end : at;
}

// TODO: or TODO(somebody): and the like. Gives where it ends, or `at`.
static int paint_tag(unsigned char *styles, const char *line, int at, int to)
{
    int end = at;
    while (end < to && (IS(line[end], UPPER | DIGIT) || line[end] == '-' || line[end] == '_'))
        end++;
    if (line[end - 1] == '-' || line[end - 1] == '_')
        return at;
    int colon = end;
    while (colon < to && IS(line[colon], SPACE))
        colon++;
    int name = colon + 1, name_end = name;
    if (colon < to && line[colon] == '(') {
        while (name_end < to && line[name_end] != ')')
            name_end++;
        if (name_end == to || name_end == name)
            return at;
        colon = name_end + 1;
    } else if (colon > end) {
        return at;
    }
    if (colon >= to || line[colon] != ':' || (colon + 1 < to && !IS(line[colon + 1], SPACE)))
        return at;
    const Word *mark = find_word(&mark_list, line + at, end - at);
    paint(styles, at, end, mark ? mark->style : UI_TEXT);
    paint(styles, name, name_end, SYN_CONSTANT);
    return colon + 1;
}

// #123 or @somebody
static bool is_all(const char *line, int from, int to, int kinds)
{
    if (from == to)
        return false;
    for (; from < to; from++)
        if (!IS(line[from], kinds) || line[from] & 0x80)
            return false;
    return true;
}

void paint_comment(unsigned char *styles, const char *line, int from, int to)
{
    paint(styles, from, to, SYN_COMMENT);
    for (int at = from; at < to;) {
        if (IS(line[at], ENDS_WORD)) {
            at++;
            continue;
        }
        int end = IS(line[at], UPPER) ? paint_tag(styles, line, at, to) : at;
        if (end > at) {
            at = end;
            continue;
        }
        if (line[at] == 'h')
            end = end_of_link(line, at, to);
        if (end > at) {
            paint(styles, at, end, SYN_URL);
            at = end;
            continue;
        }
        for (end = at; end < to && !IS(line[end], ENDS_WORD);)
            end++;
        const Word *mark = IS(line[at], UPPER) ? find_word(&mark_list, line + at, end - at) : NULL;
        if (mark)
            paint(styles, at, end, mark->style);
        else if (line[at] == '#' && is_all(line, at + 1, end, DIGIT))
            paint(styles, at, end, SYN_NUMBER);
        else if (line[at] == '@' && is_all(line, at + 1, end, LETTER | DIGIT))
            paint(styles, at, end, SYN_TAG);
        at = end;
    }
}
