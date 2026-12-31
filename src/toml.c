#include "toml.h"

#include <string.h>

#define MOST_NESTED 8

typedef struct {
    const char *at, *end;
    int line;
    int nested;
    Buf path, value;
    long table_len; // how much of the path is the last [table]
    TomlValue *each;
    void *user;
    const char *problem; // NULL while all is well
} Reader;

static bool fail(Reader *r, const char *problem)
{
    if (!r->problem)
        r->problem = problem;
    return false;
}

static char peek(const Reader *r)
{
    return r->at < r->end ? *r->at : '\0';
}

static bool take(Reader *r, char c)
{
    if (r->at == r->end || *r->at != c)
        return false;
    r->at++;
    return true;
}

static bool take_three(Reader *r, char c)
{
    if (r->end - r->at < 3 || r->at[0] != c || r->at[1] != c || r->at[2] != c)
        return false;
    r->at += 3;
    return true;
}

static void skip_blanks(Reader *r)
{
    while (peek(r) == ' ' || peek(r) == '\t' || peek(r) == '\r')
        r->at++;
}

static void skip_comment(Reader *r)
{
    skip_blanks(r);
    if (peek(r) == '#')
        while (r->at < r->end && *r->at != '\n')
            r->at++;
}

static void skip_lines(Reader *r)
{
    skip_comment(r);
    while (take(r, '\n')) {
        r->line++;
        skip_comment(r);
    }
}

// ---- Strings

static bool add_character(Buf *to, unsigned long code)
{
    if (code < 0x80) {
        buf_add_char(to, code);
    } else if (code < 0x800) {
        buf_add_char(to, 0xc0 | code >> 6);
        buf_add_char(to, 0x80 | (code & 63));
    } else if (code < 0x10000) {
        buf_add_char(to, 0xe0 | code >> 12);
        buf_add_char(to, 0x80 | (code >> 6 & 63));
        buf_add_char(to, 0x80 | (code & 63));
    } else {
        return false;
    }
    return true;
}

static bool read_escape(Reader *r, Buf *to)
{
    static const char letters[] = "btnfr\"\\e", meanings[] = "\b\t\n\f\r\"\\\033";
    char c = peek(r);
    const char *found = c ? strchr(letters, c) : NULL;
    if (found) {
        r->at++;
        buf_add_char(to, meanings[found - letters]);
        return true;
    }
    int digits = c == 'u' ? 4 : c == 'U' ? 8 : 0;
    unsigned long code = 0;
    for (int i = 0; i < digits; i++) {
        r->at++;
        char digit = peek(r), letter = digit | 32;
        bool is_digit = digit >= '0' && digit <= '9', is_letter = letter >= 'a' && letter <= 'f';
        if (!is_digit && !is_letter)
            return fail(r, "this \\u needs more digits");
        code = code << 4 | (is_digit ? digit - '0' : letter - 'a' + 10);
    }
    if (digits == 0 || !add_character(to, code))
        return fail(r, "there is no such \\ in a string");
    r->at++;
    return true;
}

// A backslash at the end of a line leaves out all the blanks that follow.
static bool joins_lines(Reader *r)
{
    const char *at = r->at;
    while (at < r->end && (*at == ' ' || *at == '\t' || *at == '\r'))
        at++;
    if (at == r->end || *at != '\n')
        return false;
    for (; at < r->end && strchr(" \t\r\n", *at); at++)
        r->line += *at == '\n';
    r->at = at;
    return true;
}

// Both kinds of string, with one quote or three. They are added to `to`.
static bool read_string(Reader *r, Buf *to)
{
    char quote = peek(r);
    bool is_long = take_three(r, quote);
    if (is_long) {
        take(r, '\r');
        if (take(r, '\n'))
            r->line++;
    } else {
        r->at++;
    }
    while (r->at < r->end) {
        if (is_long ? take_three(r, quote) : take(r, quote)) {
            while (is_long && take(r, quote)) // up to two may come before the end
                buf_add_char(to, quote);
            return true;
        }
        if (*r->at == '\n') {
            if (!is_long)
                break;
            r->line++;
        }
        if (quote == '"' && take(r, '\\')) {
            if (!(is_long && joins_lines(r)) && !read_escape(r, to))
                return false;
        } else {
            buf_add_char(to, *r->at++);
        }
    }
    return fail(r, "a quote is missing");
}

// ---- Names

static bool is_name_character(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}

// a."b.c".d, added to the path.
static bool read_names(Reader *r)
{
    do {
        skip_blanks(r);
        if (r->path.len > 0)
            buf_add_char(&r->path, TOML_STEP);
        if (peek(r) == '"' || peek(r) == '\'') {
            if (!read_string(r, &r->path))
                return false;
        } else {
            if (!is_name_character(peek(r)))
                return fail(r, "a name was expected here");
            while (is_name_character(peek(r)))
                buf_add_char(&r->path, *r->at++);
        }
        skip_blanks(r);
    } while (take(r, '.'));
    return true;
}

// ---- Values

static bool read_value(Reader *r);

static bool give(Reader *r, const char *value, int line)
{
    const char *path = buf_string(&r->path);
    if (r->path.failed || r->value.failed)
        return fail(r, "out of memory");
    r->each(r->user, path, value, line);
    return true;
}

static bool read_pair(Reader *r)
{
    long len = r->path.len;
    if (!read_names(r))
        return false;
    if (!take(r, '='))
        return fail(r, "an = was expected here");
    skip_blanks(r);
    if (!read_value(r))
        return false;
    r->path.len = len;
    return true;
}

static bool read_list(Reader *r)
{
    for (;;) {
        skip_lines(r);
        if (take(r, ']'))
            return true;
        if (!read_value(r))
            return false;
        skip_lines(r);
        if (!take(r, ',') && peek(r) != ']')
            return fail(r, "a ] is missing");
    }
}

static bool read_table(Reader *r)
{
    for (;;) {
        skip_lines(r);
        if (take(r, '}'))
            return true;
        if (!read_pair(r))
            return false;
        skip_lines(r);
        if (!take(r, ',') && peek(r) != '}')
            return fail(r, "a } is missing");
    }
}

static bool is_plain_value(const char *value)
{
    if (strcmp(value, "true") == 0 || strcmp(value, "false") == 0)
        return true;
    return strspn(value, "+-0123456789") > 0;
}

static bool read_value(Reader *r)
{
    char c = peek(r);
    int line = r->line;
    buf_clear(&r->value);
    if (c == '[' || c == '{') {
        r->at++;
        if (r->nested == MOST_NESTED)
            return fail(r, "this is too deep in other lists");
        if (!give(r, NULL, line))
            return false;
        r->nested++;
        bool ok = c == '[' ? read_list(r) : read_table(r);
        r->nested--;
        return ok;
    }
    if (c == '"' || c == '\'') {
        if (!read_string(r, &r->value))
            return false;
    } else {
        while (r->at < r->end && !strchr(" \t\r\n,]}#", *r->at))
            buf_add_char(&r->value, *r->at++);
        if (!is_plain_value(buf_string(&r->value)))
            return fail(r, r->value.len ? "this needs quotes around it" : "a value was expected here");
    }
    return give(r, buf_string(&r->value), line);
}

// ---- The file

static bool read_heading(Reader *r)
{
    bool is_double = take(r, '[');
    r->path.len = 0;
    if (!read_names(r))
        return false;
    if (!take(r, ']') || (is_double && !take(r, ']')))
        return fail(r, "a ] is missing");
    r->table_len = r->path.len;
    return give(r, NULL, r->line);
}

bool toml_read(const char *text, long len, TomlValue *each, void *user, Buf *problem)
{
    Reader r = {.at = text, .end = text + len, .line = 1, .each = each, .user = user};
    for (skip_lines(&r); r.at < r.end; skip_lines(&r)) {
        r.path.len = r.table_len;
        bool ok = take(&r, '[') ? read_heading(&r) : read_pair(&r);
        skip_comment(&r);
        if (!ok || (r.at < r.end && *r.at != '\n' && !fail(&r, "there is more here than one setting")))
            break;
    }
    buf_free(&r.path);
    buf_free(&r.value);
    if (r.problem)
        buf_printf(problem, "line %d: %s", r.line, r.problem);
    return r.problem == NULL;
}
