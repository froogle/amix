// The colours of Python, as Helix gives them.
//
// Each line is read once from left to right. Brackets, strings and the parts in
// braces of f-strings are all levels on one stack, as they can be in each other
// in any order. A few names keep a colour wherever they are used: parameters
// in their function, and what import and as give a name to.
#include <string.h>

#include "highlight_words.h"
#include "line_state.h"

// How a statement started, or how far it has got.
typedef enum {
    START,
    EXPRESSION,
    HEADER, // if, while, with and so on, up to the colon
    IMPORT,
    FROM,       // from a.b
    FROM_NAMES, // from a.b import c
    DEF,
    CLASS,
    DECORATOR,
    CASE,
    RAISE,
    TYPE_ALIAS,
} Statement;

// What a level is. Level 0 is the statement itself.
enum {
    BRACKET,
    PARAMETERS,    // of def
    BASES,         // of a class
    REPLACEMENT,   // {this} in an f-string
    FORMAT_VALUE,  // f"{a:{this}}"
    FORMAT,        // f"{a:this}", which is read as a string is
    KIND = 7,
    WAITS_FOR_IN = 8, // after for
    IS_TYPE = 16,     // names here are types
    // A string has other bits.
    IS_STRING = 128,
    IS_TRIPLE = 1,
    IS_DOUBLE = 2, // " and not '
    IS_RAW = 4,
    IS_BYTES = 8,
    HAS_REPLACEMENTS = 16,
};

// What came just before.
enum {
    OTHER,
    VALUE,
    DOT, // after a value
    ITEM_START,
    STAR, // at the start of an item
    AFTER_AS,
    AFTER_YIELD,
    AFTER_DEF,
    AFTER_CLASS,
};

// A scope is a function with its indent, or a lambda with its level.
enum { IS_LAMBDA = 128, WAITS_FOR_COLON = 64, MOST_INDENT = 127 };

// ---- Words

typedef enum {
    WORD_IN_STATEMENT, // any keyword that needs no more care
    STATEMENT_WORD,    // only starts a statement
    BLOCK_WORD,        // the same, and a colon follows
    IF_WORD,
    FOR_WORD,
    IN_WORD,
    AS_WORD,
    FROM_WORD,
    IMPORT_WORD,
    DEF_WORD,
    CLASS_WORD,
    LAMBDA_WORD,
    RAISE_WORD,
    YIELD_WORD,
    NONE_WORD,
    // The rest may be names as well.
    ASYNC_WORD,
    AWAIT_WORD,
    MATCH_WORD,
    CASE_WORD,
    TYPE_WORD,
    PRINT_WORD,
    SELF_WORD,
    MAKER_WORD, // __init__
    BUILTIN_FUNCTION,
    BUILTIN_TYPE,
} Role;

#define FUNCTION(name) {name, SYN_FUNCTION_BUILTIN, BUILTIN_FUNCTION}
#define TYPE(name) {name, SYN_TYPE_BUILTIN, BUILTIN_TYPE}

static const Word words[] = {
    {"and", SYN_KEYWORD_OPERATOR, WORD_IN_STATEMENT}, {"or", SYN_KEYWORD_OPERATOR, WORD_IN_STATEMENT},
    {"not", SYN_KEYWORD_OPERATOR, WORD_IN_STATEMENT}, {"is", SYN_KEYWORD_OPERATOR, WORD_IN_STATEMENT},
    {"in", SYN_KEYWORD_OPERATOR, IN_WORD}, {"del", SYN_KEYWORD_OPERATOR, STATEMENT_WORD},
    {"True", SYN_BOOLEAN, NONE_WORD}, {"False", SYN_BOOLEAN, NONE_WORD}, {"None", SYN_CONSTANT_BUILTIN, NONE_WORD},
    {"global", SYN_KEYWORD, STATEMENT_WORD}, {"nonlocal", SYN_KEYWORD, STATEMENT_WORD}, {"class", SYN_KEYWORD, CLASS_WORD},
    {"as", SYN_CONTROL, AS_WORD}, {"assert", SYN_CONTROL, STATEMENT_WORD}, {"from", SYN_CONTROL, FROM_WORD},
    {"pass", SYN_CONTROL, STATEMENT_WORD}, {"with", SYN_CONTROL, BLOCK_WORD},
    {"if", SYN_CONDITIONAL, IF_WORD}, {"else", SYN_CONDITIONAL, IF_WORD}, {"elif", SYN_CONDITIONAL, BLOCK_WORD},
    {"raise", SYN_EXCEPTION, RAISE_WORD}, {"try", SYN_EXCEPTION, BLOCK_WORD}, {"except", SYN_EXCEPTION, BLOCK_WORD},
    {"finally", SYN_EXCEPTION, BLOCK_WORD},
    {"def", SYN_KEYWORD_FUNCTION, DEF_WORD}, {"lambda", SYN_KEYWORD_FUNCTION, LAMBDA_WORD},
    {"import", SYN_IMPORT, IMPORT_WORD},
    {"while", SYN_REPEAT, BLOCK_WORD}, {"for", SYN_REPEAT, FOR_WORD}, {"break", SYN_REPEAT, STATEMENT_WORD},
    {"continue", SYN_REPEAT, STATEMENT_WORD},
    {"return", SYN_RETURN, STATEMENT_WORD}, {"yield", SYN_RETURN, YIELD_WORD},
    {"async", SYN_KEYWORD, ASYNC_WORD}, {"await", SYN_CONTROL, AWAIT_WORD},
    {"match", SYN_CONDITIONAL, MATCH_WORD}, {"case", SYN_CONDITIONAL, CASE_WORD},
    {"type", SYN_KEYWORD, TYPE_WORD}, {"print", SYN_KEYWORD, PRINT_WORD}, {"exec", SYN_KEYWORD, PRINT_WORD},
    {"self", SYN_VARIABLE_BUILTIN, SELF_WORD}, {"cls", SYN_VARIABLE_BUILTIN, SELF_WORD},
    {"__new__", SYN_CONSTRUCTOR, MAKER_WORD}, {"__init__", SYN_CONSTRUCTOR, MAKER_WORD},
    FUNCTION("abs"), FUNCTION("all"), FUNCTION("any"), FUNCTION("ascii"), FUNCTION("bin"), FUNCTION("breakpoint"),
    FUNCTION("bytearray"), FUNCTION("callable"), FUNCTION("chr"), FUNCTION("classmethod"), FUNCTION("compile"),
    FUNCTION("complex"), FUNCTION("delattr"), FUNCTION("dir"), FUNCTION("divmod"), FUNCTION("enumerate"), FUNCTION("eval"),
    FUNCTION("filter"), FUNCTION("format"), FUNCTION("getattr"), FUNCTION("globals"), FUNCTION("hasattr"), FUNCTION("hash"),
    FUNCTION("help"), FUNCTION("hex"), FUNCTION("id"), FUNCTION("input"), FUNCTION("isinstance"), FUNCTION("issubclass"),
    FUNCTION("iter"), FUNCTION("len"), FUNCTION("locals"), FUNCTION("map"), FUNCTION("max"), FUNCTION("memoryview"),
    FUNCTION("min"), FUNCTION("next"), FUNCTION("object"), FUNCTION("oct"), FUNCTION("open"), FUNCTION("ord"), FUNCTION("pow"),
    FUNCTION("property"), FUNCTION("range"), FUNCTION("repr"), FUNCTION("reversed"), FUNCTION("round"), FUNCTION("setattr"),
    FUNCTION("slice"), FUNCTION("sorted"), FUNCTION("staticmethod"), FUNCTION("sum"), FUNCTION("super"), FUNCTION("vars"),
    FUNCTION("zip"), FUNCTION("__import__"),
    TYPE("bool"), TYPE("bytes"), TYPE("dict"), TYPE("float"), TYPE("frozenset"), TYPE("int"), TYPE("list"), TYPE("set"),
    TYPE("str"), TYPE("tuple"),
    TYPE("BaseException"), TYPE("Exception"), TYPE("ArithmeticError"), TYPE("BufferError"), TYPE("LookupError"),
    TYPE("AssertionError"), TYPE("AttributeError"), TYPE("EOFError"), TYPE("FloatingPointError"), TYPE("GeneratorExit"),
    TYPE("ImportError"), TYPE("ModuleNotFoundError"), TYPE("IndexError"), TYPE("KeyError"), TYPE("KeyboardInterrupt"),
    TYPE("MemoryError"), TYPE("NameError"), TYPE("NotImplementedError"), TYPE("OSError"), TYPE("OverflowError"),
    TYPE("RecursionError"), TYPE("ReferenceError"), TYPE("RuntimeError"), TYPE("StopIteration"), TYPE("StopAsyncIteration"),
    TYPE("SyntaxError"), TYPE("IndentationError"), TYPE("TabError"), TYPE("SystemError"), TYPE("SystemExit"), TYPE("TypeError"),
    TYPE("UnboundLocalError"), TYPE("UnicodeError"), TYPE("UnicodeEncodeError"), TYPE("UnicodeDecodeError"),
    TYPE("UnicodeTranslateError"), TYPE("ValueError"), TYPE("ZeroDivisionError"), TYPE("EnvironmentError"), TYPE("IOError"),
    TYPE("WindowsError"), TYPE("BlockingIOError"), TYPE("ChildProcessError"), TYPE("ConnectionError"), TYPE("BrokenPipeError"),
    TYPE("ConnectionAbortedError"), TYPE("ConnectionRefusedError"), TYPE("ConnectionResetError"), TYPE("FileExistsError"),
    TYPE("FileNotFoundError"), TYPE("InterruptedError"), TYPE("IsADirectoryError"), TYPE("NotADirectoryError"),
    TYPE("PermissionError"), TYPE("ProcessLookupError"), TYPE("TimeoutError"), TYPE("Warning"), TYPE("UserWarning"),
    TYPE("DeprecationWarning"), TYPE("PendingDeprecationWarning"), TYPE("SyntaxWarning"), TYPE("RuntimeWarning"),
    TYPE("FutureWarning"), TYPE("ImportWarning"), TYPE("UnicodeWarning"), TYPE("BytesWarning"), TYPE("ResourceWarning"),
};
static WordList word_list = {words, sizeof words / sizeof *words, {0}, false};

// ---- The line being read

static PythonState *state;
static const char *text;
static int length;
static unsigned char *styles;

static char char_at(int at)
{
    return at < length ? text[at] : '\0';
}

static int skip(int at, int kinds)
{
    while (at < length && IS(text[at], kinds))
        at++;
    return at;
}

static char next_char(int at)
{
    return char_at(skip(at, SPACE));
}

static bool is_assigned(int at)
{
    at = skip(at, SPACE);
    return char_at(at) == '=' && char_at(at + 1) != '=';
}

static bool is_word_at(int at, const char *word)
{
    int len = strlen(word);
    return length - at >= len && memcmp(text + at, word, len) == 0 && !IS(char_at(at + len), LETTER | DIGIT);
}

// ---- Levels

static unsigned char *level(void)
{
    return &state->levels[state->depth];
}

static bool is_at(int kind)
{
    return !(*level() & IS_STRING) && (*level() & KIND) == kind;
}

static bool is_in_text(void)
{
    return *level() & IS_STRING || is_at(FORMAT);
}

// Nothing real is as deep as this; there, brackets are just not followed.
static bool open_level(int kind)
{
    if (state->depth + 1 == MAX_PYTHON_LEVELS)
        return false;
    state->levels[++state->depth] = kind;
    return true;
}

static void close_level(void)
{
    if (state->depth > 0)
        state->levels[state->depth--] = 0;
}

// ---- Names that keep their colour

static const unsigned char kept_styles[] = {SYN_PARAMETER, SYN_NAMESPACE, SYN_VARIABLE_BUILTIN};

// Three bytes for a name. The first two bits are left for its colour.
static void make_key(int from, int to, unsigned char *key)
{
    unsigned int hash = to - from;
    for (int i = from; i < to; i++)
        hash = (hash << 5) + hash + (unsigned char)text[i];
    hash ^= hash >> 22;
    key[0] = hash >> 16 & 63;
    key[1] = hash >> 8;
    key[2] = hash;
}

// Imports leave some room for the parameters of functions.
static void keep_name(int from, int to, StyleName style)
{
    unsigned char key[3];
    make_key(from, to, key);
    for (int i = 0; i < 3; i++)
        if (kept_styles[i] == style)
            key[0] |= i << 6;
    for (int i = 0; i < state->name_count; i++)
        if (memcmp(state->names[i], key, sizeof key) == 0 && state->scope_count == 0)
            return;
    if (state->name_count < (state->scope_count == 0 ? MAX_PYTHON_IMPORTS : MAX_PYTHON_NAMES))
        memcpy(state->names[state->name_count++], key, sizeof key);
}

// The colour it keeps, or `otherwise`.
static StyleName kept_style(int from, int to, StyleName otherwise)
{
    unsigned char key[3];
    make_key(from, to, key);
    for (int i = state->name_count - 1; i >= 0; i--) {
        const unsigned char *name = state->names[i];
        if (name[2] == key[2] && name[1] == key[1] && (name[0] & 63) == key[0])
            return kept_styles[name[0] >> 6];
    }
    return otherwise;
}

static void open_scope(int where)
{
    if (state->scope_count == MAX_PYTHON_SCOPES)
        return;
    state->scopes[state->scope_count][0] = where;
    state->scopes[state->scope_count++][1] = state->name_count;
}

static void close_scope(void)
{
    unsigned char *scope = state->scopes[--state->scope_count];
    int first = scope[1];
    memset(state->names[first], 0, (state->name_count - first) * sizeof *state->names);
    state->name_count = first;
    memset(scope, 0, sizeof *state->scopes);
}

// The lambda at this level, or NULL.
static unsigned char *lambda_here(void)
{
    unsigned char *scope = state->scope_count ? state->scopes[state->scope_count - 1] : NULL;
    bool is_here = scope && scope[0] & IS_LAMBDA && (scope[0] & 63) == state->depth;
    return is_here ? scope : NULL;
}

static bool waits_for_colon(void)
{
    const unsigned char *lambda = lambda_here();
    return lambda && *lambda & WAITS_FOR_COLON;
}

static void end_lambdas(void)
{
    while (lambda_here())
        close_scope();
}

// ---- Statements

static void start_statement(void)
{
    state->statement = START;
    state->levels[0] = 0;
    state->last = OTHER;
}

static int indent_of_line(int first)
{
    int columns = 0;
    for (int i = 0; i < first; i++)
        columns = text[i] == '\t' ? (columns | 7) + 1 : columns + 1;
    return columns < MOST_INDENT ? columns : MOST_INDENT;
}

static void leave_functions(int indent)
{
    while (state->scope_count && (state->scopes[state->scope_count - 1][0] & IS_LAMBDA || state->scopes[state->scope_count - 1][0] >= indent))
        close_scope();
}

// ---- Strings

static int escape_length(int at)
{
    char c = char_at(at + 1);
    int most = 0, kinds = HEX;
    if (IS(c, DIGIT))
        return IS(char_at(at + 2), DIGIT) && IS(char_at(at + 3), DIGIT) ? 4 : 0;
    if (c == 'x')
        most = 2;
    else if (c == 'u' || c == 'U')
        most = *level() & IS_BYTES ? 0 : c == 'u' ? 4 : 8;
    else if (c == 'N' && !(*level() & IS_BYTES) && char_at(at + 2) == '{') {
        const char *end = memchr(text + at, '}', length - at);
        return end ? end + 1 - (text + at) : 0;
    } else
        return c != '\0' && strchr("'\"abfrntv\\", c) ? 2 : at + 1 == length;
    for (int i = 0; i < most; i++)
        if (!IS(char_at(at + 2 + i), kinds))
            return 0;
    return most ? 2 + most : 0;
}

static bool closes_string(int at, int kind)
{
    char quote = kind & IS_DOUBLE ? '"' : '\'';
    return text[at] == quote && (!(kind & IS_TRIPLE) || (char_at(at + 1) == quote && char_at(at + 2) == quote));
}

// Reads on in a string, or in the format after the colon in an f-string.
static int read_text(int at)
{
    bool is_format = is_at(FORMAT);
    int kind = is_format ? HAS_REPLACEMENTS : *level();
    for (; at < length; at++) {
        char c = text[at];
        styles[at] = SYN_STRING;
        if (c == '\\' && !is_format) {
            int len = kind & IS_RAW ? 0 : escape_length(at);
            paint(styles, at, at + len, SYN_ESCAPE);
            bool skips_next = len == 0 && at + 1 < length && !(kind & HAS_REPLACEMENTS && text[at + 1] == '{');
            if (skips_next)
                styles[at + 1] = SYN_STRING;
            at += len ? len - 1 : skips_next;
        } else if (is_format && c == '}') {
            close_level();
            styles[at] = is_at(REPLACEMENT) ? SYN_PUNCTUATION_SPECIAL : SYN_BRACKET;
            close_level();
            return at + 1;
        } else if (!is_format && closes_string(at, kind)) {
            int end = at + (kind & IS_TRIPLE ? 3 : 1);
            paint(styles, at, end, SYN_STRING);
            close_level();
            state->last = VALUE;
            return end;
        } else if (c == '{' && kind & HAS_REPLACEMENTS) {
            if (!is_format && char_at(at + 1) == '{') {
                styles[++at] = SYN_STRING;
            } else if (open_level(is_format ? FORMAT_VALUE : REPLACEMENT)) {
                styles[at] = is_format ? SYN_BRACKET : SYN_PUNCTUATION_SPECIAL;
                state->last = OTHER;
                return at + 1;
            }
        }
    }
    return length;
}

// Whether a string that must end in this line does. One that doesn't is left
// plain, so that it doesn't matter to the rest while it is being typed.
static bool ends_in_line(int at, char quote)
{
    for (; at < length; at++) {
        if (text[at] == '\\')
            at++;
        else if (text[at] == quote)
            return true;
    }
    return at > length || text[length - 1] == '\\';
}

// The bits for a string whose quote is at `end`, after any letters from `at`.
static int kind_of_string(int at, int end)
{
    int kind = IS_STRING;
    for (; at < end; at++)
        switch (text[at] | 32) {
        case 'r':
            kind |= IS_RAW;
            break;
        case 'b':
            kind |= IS_BYTES;
            break;
        case 'f':
        case 't':
            kind |= HAS_REPLACEMENTS;
            break;
        case 'u':
            break;
        default:
            return 0;
        }
    if (text[end] == '"')
        kind |= IS_DOUBLE;
    if (char_at(end + 1) == text[end] && char_at(end + 2) == text[end])
        kind |= IS_TRIPLE;
    return kind;
}

static int start_string(int at, int quote, int kind)
{
    int end = quote + (kind & IS_TRIPLE ? 3 : 1);
    bool is_string = (kind & IS_TRIPLE || ends_in_line(end, text[quote])) && open_level(kind);
    if (is_string)
        paint(styles, at, end, SYN_STRING);
    return end;
}

// At the end of a line. Only a backslash carries on a string of one line.
static void leave_unfinished_string(void)
{
    if (!is_in_text())
        return;
    int depth = state->depth;
    while (depth > 0 && !(state->levels[depth] & IS_STRING))
        depth--;
    if (state->levels[depth] & IS_TRIPLE || (length > 0 && text[length - 1] == '\\'))
        return;
    while (state->depth >= depth && state->depth > 0)
        close_level();
}

// ---- Names

// An import's a.b.c as d gives a name to d only.
static bool as_follows(int at)
{
    while (at < length && (IS(text[at], LETTER | DIGIT | SPACE) || text[at] == '.')) {
        if (IS(text[at], SPACE) && is_word_at(skip(at, SPACE), "as"))
            return true;
        at++;
    }
    return false;
}

static bool is_constant(int from, int to)
{
    while (from < to && text[from] == '_')
        from++;
    return from < to && is_all_capitals(text + from, to - from);
}

// Colours a name by where it is, and keeps it if it is given its meaning here.
static void read_name(int from, int to, int role)
{
    int last = state->last, statement = state->statement;
    bool is_type = *level() & IS_TYPE, is_called = last != AFTER_CLASS && next_char(to) == '(', is_member = last == DOT;
    bool is_first = last == ITEM_START || last == STAR;
    bool is_def = last == AFTER_DEF, is_decorator = statement == DECORATOR && state->depth == 0 && (next_char(to) == '\0' || next_char(to) == '#');
    StyleName style = is_member ? SYN_MEMBER : SYN_VARIABLE, kept = UI_TEXT;

    if (waits_for_colon()) {
        if (last == ITEM_START && !is_assigned(to))
            style = kept = SYN_PARAMETER;
    } else if (is_at(PARAMETERS) && !is_type && is_first && (last != STAR || next_char(to) != ':')) {
        style = kept = SYN_PARAMETER;
    } else if (statement == IMPORT || statement == FROM || statement == FROM_NAMES) {
        style = is_member ? SYN_VARIABLE : SYN_NAMESPACE;
        if (last == AFTER_AS || (statement == IMPORT && !as_follows(to)))
            kept = SYN_NAMESPACE;
        if (statement == FROM && is_word_at(from, "__future__"))
            style = UI_TEXT;
    } else if (statement == CASE) {
        is_called = false;
        style = is_member || last == STAR || last == AFTER_AS || is_assigned(to) ? SYN_VARIABLE : SYN_NAMESPACE;
        if (to == from + 1 && text[from] == '_')
            style = UI_TEXT;
    }
    if (role == SELF_WORD) {
        style = SYN_VARIABLE_BUILTIN;
        if (is_at(PARAMETERS) && kept == SYN_PARAMETER && !is_assigned(to) && next_char(to) != ':')
            kept = SYN_VARIABLE_BUILTIN;
    }

    bool is_capital = IS(text[from], UPPER);
    char next = next_char(to);
    bool is_base = is_at(BASES) && last == ITEM_START && (next == ',' || next == ')' || next == '\0');
    if (is_capital || is_type || is_base || last == AFTER_CLASS)
        style = SYN_TYPE;
    if (is_def || is_decorator || is_called)
        style = is_called && is_member ? SYN_METHOD : SYN_FUNCTION;
    bool is_builtin = role == BUILTIN_FUNCTION || role == TYPE_WORD || role == PRINT_WORD;
    if (is_called && is_builtin && !is_member && !is_def)
        style = SYN_FUNCTION_BUILTIN;
    if ((is_called || is_def) && (role == MAKER_WORD || (is_capital && !is_def)))
        style = SYN_CONSTRUCTOR;
    if (role == BUILTIN_TYPE)
        style = SYN_TYPE_BUILTIN;
    if (is_constant(from, to))
        style = SYN_CONSTANT;

    if (kept == UI_TEXT)
        style = kept_style(from, to, style);
    else
        keep_name(from, to, kept);
    paint(styles, from, to, style);
    state->last = VALUE;
}

// ---- Words that may be names

// Whether the brackets that open here all close before the colon that ends the
// line, or for `case` before any colon.
static bool colon_follows(int at, bool ends_line)
{
    int depth = 0;
    for (; at < length && text[at] != '#'; at++) {
        char c = text[at];
        if (c == '"' || c == '\'') {
            for (at++; at < length && text[at] != c; at++)
                at += text[at] == '\\';
        } else if (c == '(' || c == '[' || c == '{') {
            depth++;
        } else if (c == ')' || c == ']' || c == '}') {
            depth--;
        } else if (c == ':' && depth == 0) {
            char next = next_char(at + 1);
            if (!ends_line || next == '\0' || next == '#')
                return true;
        }
    }
    return depth > 0 && !ends_line;
}

static bool is_keyword(int role, int to)
{
    int at = skip(to, SPACE);
    char next = char_at(at);
    bool value_follows = IS(next, LETTER | DIGIT) || next == '"' || next == '\'';
    bool any_value_follows = value_follows || (next != '\0' && strchr("([{-~", next)) || (next == '*' && !is_assigned(at + 1));
    bool starts = state->statement == START;
    switch (role) {
    case ASYNC_WORD:
        return is_word_at(at, "def") || is_word_at(at, "with") || is_word_at(at, "for");
    case AWAIT_WORD:
        return any_value_follows;
    case MATCH_WORD:
        return starts && any_value_follows && colon_follows(at, true);
    case CASE_WORD:
        return starts && any_value_follows && colon_follows(at, false);
    case TYPE_WORD:
        return starts && IS(next, LETTER) && !is_word_at(at, "in") && !is_word_at(at, "is") && !is_word_at(at, "if");
    case PRINT_WORD:
        value_follows = value_follows && !is_word_at(at, "in") && !is_word_at(at, "is") && !is_word_at(at, "if") && !is_word_at(at, "and") && !is_word_at(at, "or");
        return starts && (value_follows || (next == '>' && char_at(at + 1) == '>' && char_at(at + 2) != '='));
    }
    return role < ASYNC_WORD;
}

// ---- Keywords

static StyleName use_keyword(const Word *word)
{
    StyleName style = word->style;
    int last = state->last, statement = state->statement;
    bool starts = statement == START;
    state->last = OTHER;
    if (starts)
        state->statement = EXPRESSION;
    switch ((Role)word->role) {
    case BLOCK_WORD:
    case MATCH_WORD:
        state->statement = HEADER;
        break;
    case IF_WORD:
        // An if in a case is its guard, which is no pattern any more.
        if (starts || statement == CASE)
            state->statement = HEADER;
        break;
    case FOR_WORD:
        end_lambdas();
        if (starts)
            state->statement = HEADER;
        *level() |= WAITS_FOR_IN;
        break;
    case IN_WORD:
        if (*level() & WAITS_FOR_IN)
            style = SYN_REPEAT;
        *level() &= ~WAITS_FOR_IN;
        break;
    case AS_WORD:
        state->last = AFTER_AS;
        break;
    case FROM_WORD:
        if (starts)
            state->statement = FROM;
        else if (last == AFTER_YIELD)
            style = SYN_RETURN;
        else if (statement == RAISE)
            style = SYN_EXCEPTION;
        break;
    case IMPORT_WORD:
        state->statement = statement == FROM ? FROM_NAMES : IMPORT;
        break;
    case DEF_WORD:
        state->statement = DEF;
        state->last = AFTER_DEF;
        open_scope(indent_of_line(skip(0, SPACE)));
        break;
    case CLASS_WORD:
        state->statement = CLASS;
        state->last = AFTER_CLASS;
        break;
    case CASE_WORD:
        state->statement = CASE;
        break;
    case RAISE_WORD:
        state->statement = RAISE;
        break;
    case TYPE_WORD:
        state->statement = TYPE_ALIAS;
        *level() |= IS_TYPE;
        break;
    case LAMBDA_WORD:
        open_scope(IS_LAMBDA | WAITS_FOR_COLON | state->depth);
        state->last = ITEM_START;
        break;
    case YIELD_WORD:
        state->last = AFTER_YIELD;
        break;
    case NONE_WORD:
        if (style == SYN_CONSTANT_BUILTIN && *level() & IS_TYPE)
            style = SYN_TYPE;
        state->last = VALUE;
        break;
    case ASYNC_WORD:
        state->statement = statement;
        break;
    default:
        break;
    }
    return style;
}

// These are never in brackets, so a bracket before one is still being typed.
static bool only_starts_statements(const Word *word)
{
    int role = word->role;
    return role == STATEMENT_WORD || role == BLOCK_WORD || role == DEF_WORD || role == CLASS_WORD || role == RAISE_WORD || role == IMPORT_WORD;
}

static int read_word(int at)
{
    int end = skip(at, LETTER | DIGIT);
    char next = char_at(end);
    int kind = (next == '"' || next == '\'') && end - at <= 2 ? kind_of_string(at, end) : 0;
    if (kind) {
        if (state->statement == START)
            state->statement = EXPRESSION;
        return start_string(at, end, kind);
    }
    const Word *word = find_word(&word_list, text + at, end - at);
    if (word && state->last != DOT && is_keyword(word->role, end)) {
        paint(styles, at, end, use_keyword(word));
        return end;
    }
    if (state->statement == START)
        state->statement = EXPRESSION;
    read_name(at, end, word ? word->role : 0);
    return end;
}

// ---- Numbers and signs

static int read_number(int at)
{
    int end = at;
    StyleName style = SYN_INTEGER;
    char base = char_at(at + 1) | 32;
    if (text[at] == '0' && (base == 'x' || base == 'b' || base == 'o')) {
        for (end = at + 2; IS(char_at(end), HEX) || char_at(end) == '_';)
            end++;
    } else {
        while (IS(char_at(end), DIGIT) || char_at(end) == '_')
            end++;
        if (char_at(end) == '.') {
            style = SYN_FLOAT;
            for (end++; IS(char_at(end), DIGIT) || (char_at(end) == '_' && IS(char_at(end - 1), DIGIT));)
                end++;
        }
        int power = end + 1 + (char_at(end + 1) == '-' || char_at(end + 1) == '+');
        if ((char_at(end) | 32) == 'e' && IS(char_at(power), DIGIT)) {
            style = SYN_FLOAT;
            for (end = power; IS(char_at(end), DIGIT) || char_at(end) == '_';)
                end++;
        }
    }
    if (char_at(end) != '\0' && strchr("jJlL", char_at(end)))
        end++;
    paint(styles, at, end, style);
    state->last = VALUE;
    return end;
}

static void open_bracket(char c)
{
    bool is_header = state->depth == 0 && !(*level() & IS_TYPE);
    int kind = BRACKET | (*level() & IS_TYPE);
    if (is_header && c == '(' && state->statement == DEF)
        kind = PARAMETERS;
    else if (is_header && c == '(' && state->statement == CLASS)
        kind = BASES;
    else if (is_header && c == '[' && (state->statement == DEF || state->statement == CLASS))
        kind |= IS_TYPE;
    open_level(kind);
    state->last = ITEM_START;
}

static void read_colon(void)
{
    if (waits_for_colon()) {
        *lambda_here() &= ~WAITS_FOR_COLON;
        return;
    }
    end_lambdas();
    if (is_at(REPLACEMENT) || is_at(FORMAT_VALUE)) {
        open_level(FORMAT);
    } else if (is_at(PARAMETERS) || (state->depth == 0 && state->statement == EXPRESSION)) {
        *level() |= IS_TYPE;
    } else if (state->depth == 0) {
        start_statement();
    }
}

static int read_operator(int at)
{
    char c = text[at], next = char_at(at + 1);
    int end = at + 1;
    if (next == c && strchr("*/<>", c))
        end++;
    if (char_at(end) == '=' && c != '~')
        end++;
    else if ((c == '-' && next == '>') || (c == '<' && next == '>'))
        end = at + 2;
    if (c == '-' && next == '>' && state->depth == 0 && state->statement == DEF)
        *level() |= IS_TYPE;
    if (c == '=' && end == at + 1 && (is_at(PARAMETERS) || (state->depth == 0 && state->statement == EXPRESSION)))
        *level() &= ~IS_TYPE;
    paint(styles, at, end, SYN_OPERATOR);
    state->last = c == '*' && state->last == ITEM_START ? STAR : OTHER;
    return end;
}

static int read_dots(int at)
{
    int end = at + 1;
    if (char_at(at + 1) == '.' && char_at(at + 2) == '.')
        end = at + 3;
    paint(styles, at, end, SYN_DELIMITER);
    state->last = end == at + 3 ? VALUE : state->last == VALUE ? DOT : OTHER;
    // from ...a: what comes next is still the start of a name.
    if (state->statement == FROM && end == at + 3)
        state->last = OTHER;
    return end;
}

static int read_sign(int at)
{
    char c = text[at], next = char_at(at + 1);
    bool in_replacement = is_at(REPLACEMENT) || is_at(FORMAT_VALUE);
    if (state->statement == START)
        state->statement = c == '@' ? DECORATOR : EXPRESSION;
    switch (c) {
    case '(':
    case '[':
    case '{':
        styles[at] = SYN_BRACKET;
        open_bracket(c);
        return at + 1;
    case ')':
    case ']':
    case '}':
        styles[at] = c == '}' && is_at(REPLACEMENT) ? SYN_PUNCTUATION_SPECIAL : SYN_BRACKET;
        end_lambdas();
        close_level();
        state->last = VALUE;
        return at + 1;
    case ',':
        styles[at] = SYN_DELIMITER;
        if (!waits_for_colon())
            end_lambdas();
        if (is_at(PARAMETERS))
            *level() &= ~IS_TYPE;
        state->last = ITEM_START;
        return at + 1;
    case ';':
        styles[at] = SYN_DELIMITER;
        if (state->depth == 0) {
            end_lambdas();
            start_statement();
        }
        return at + 1;
    case ':':
        if (next == '=' && !in_replacement)
            return read_operator(at);
        styles[at] = SYN_DELIMITER;
        state->last = OTHER;
        read_colon();
        return at + 1;
    case '.':
        return read_dots(at);
    case '@':
        if (next == '=')
            return read_operator(at);
        if (state->statement == DECORATOR && state->last == OTHER && state->depth == 0)
            styles[at] = SYN_FUNCTION;
        break;
    case '!':
        if (next == '=')
            return read_operator(at);
        if (in_replacement) {
            int end = skip(at + 1, LETTER);
            paint(styles, at, end, SYN_STRING);
            return end;
        }
        break;
    case '-':
    case '+':
    case '*':
    case '/':
    case '%':
    case '&':
    case '|':
    case '^':
    case '<':
    case '>':
    case '=':
    case '~':
        return read_operator(at);
    }
    state->last = OTHER;
    return at + 1;
}

// ---- A line

static void read_code(int at)
{
    while (at < length) {
        char c = text[at];
        if (is_in_text())
            at = read_text(at);
        else if (IS(c, SPACE))
            at++;
        else if (IS(c, LETTER))
            at = read_word(at);
        else if (IS(c, DIGIT) || (c == '.' && IS(char_at(at + 1), DIGIT)))
            at = read_number(at);
        else if (c == '"' || c == '\'')
            at = read_word(at);
        else if (c == '#') {
            paint_comment(styles, text, at, length);
            return;
        } else if (c == '\\' && at + 1 == length) {
            state->goes_on = true;
            return;
        } else
            at = read_sign(at);
    }
}

static bool is_in_string(void)
{
    for (int i = 1; i <= state->depth; i++)
        if (state->levels[i] & IS_STRING)
            return true;
    return false;
}

static void start_line(void)
{
    int first = skip(0, SPACE);
    if (first == length || text[first] == '#')
        return;
    bool carries_on = state->depth > 0 || state->goes_on;
    state->goes_on = false;
    if (state->depth > 0 && !is_in_string()) {
        int end = skip(first, LETTER | DIGIT);
        const Word *word = find_word(&word_list, text + first, end - first);
        if (word && only_starts_statements(word) && !(word->role == IMPORT_WORD && state->statement == FROM)) {
            carries_on = false;
            while (state->depth > 0)
                close_level();
        }
    }
    if (!carries_on) {
        leave_functions(indent_of_line(first));
        start_statement();
    }
}

void highlight_python(LineState *before, const char *line, int len, unsigned char *line_styles)
{
    state = &before->python;
    text = line;
    length = len;
    styles = line_styles;
    paint(styles, 0, len, UI_TEXT);
    // There is more of this line, so brackets and strings would seem unfinished.
    if (len == MOST_OF_A_LINE)
        return;
    if (!is_in_text())
        start_line();
    read_code(0);
    leave_unfinished_string();
    // Nothing is left to remember of a statement that is over.
    if (state->depth == 0 && !state->goes_on) {
        end_lambdas();
        start_statement();
    }
}

LineStart python_line_start(const PythonState *state)
{
    LineStart start = {.depth = state->depth, .in_code = true};
    for (int i = 1; i <= state->depth; i++)
        if (state->levels[i] & IS_STRING)
            start.in_code = false;
    return start;
}
