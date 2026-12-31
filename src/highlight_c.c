// Colours for C and C++.
//
// A line is first cut into tokens: comments, strings, numbers and preprocessor
// lines get their colours there. The names among the tokens then get theirs
// from where they stand. That is a guess at what a compiler would know, and it
// follows what Helix makes of the same text.
#include <string.h>

#include "highlight_words.h"
#include "line_state.h"

// What goes on from the line above.
typedef enum { CODE, BLOCK_COMMENT, LINE_COMMENT, STRING, RAW_STRING } Inside;

// What a preprocessor line has after its first word.
typedef enum { NO_DIRECTIVE, PLAIN_TEXT, EXPRESSION, INCLUDED } Directive;

// What an open bracket is.
typedef enum {
    TOP,        // of the file, or in a namespace
    MEMBERS,    // { of a struct or class
    VARIANTS,   // { of an enum
    BLOCK,      // { of statements
    VALUES,     // { of a list of values
    PARENS,     // ( in an expression
    ARGUMENTS,  // ( of a call
    CONTROL,    // ( after if, while, for and switch
    PARAMETERS, // ( of a function being declared
    DECLARATOR, // ( in int (*name)(void)
    CAST,       // ( round a type
    ANGLES,     // < of a template
    SQUARE,
    CAPTURE,    // [ of a lambda
    ATTRIBUTES, // [[
} Level;

// How far a statement, a parameter or the like has got.
typedef enum {
    START,
    AFTER_TYPE,   // a name is being declared next
    AFTER_NAME,   // of what is being declared
    VALUE_NEXT,  // names are values
    FIRST_VALUE,  // the same, in a declaration: after a comma comes another name
    CASE_VALUE,   // the same, up to a :
    TAG_NAME,     // after struct, class, union, enum and typename
    SPACE_NAME,   // after namespace
    USING_NAME,   // after using
    NEW_TYPE,     // after new
    LABEL_NAME,   // after goto
    BASES,        // class Name : these
    INITIALIZERS, // Name() : these(1)
    RESULT_TYPE,  // auto name() -> this
} Stage;

// Set beside the stage: the names declared are those of types.
#define IS_TYPEDEF 0x80

// ---- Keywords

typedef enum {
    NO_ROLE,
    TYPE_WORD,
    MODIFIER,
    EXTERN_WORD,
    ATTRIBUTE_WORD,
    TAG_WORD,
    ENUM_WORD,
    TYPENAME_WORD,
    NAMESPACE_WORD,
    TEMPLATE_WORD,
    TYPEDEF_WORD,
    USING_WORD,
    VALUE_WORD,
    BEFORE_VALUE, // return and such
    CASE_WORD,
    GOTO_WORD,
    NEW_WORD,
    CONTROL_WORD,
    CATCH_WORD,
    RESTARTS,     // else, do, try
    ACCESS_WORD,
    OPERATOR_WORD,
    CAST_WORD,
    REQUIRES_WORD,
    DEFAULT_WORD,
    AFTER_FUNCTION, // only means something there: override and final
} Role;

#define C_WORDS(null)                                                                                          \
    {"sizeof", SYN_KEYWORD, BEFORE_VALUE}, {"enum", SYN_STORAGE_TYPE, ENUM_WORD},                                       \
    {"struct", SYN_STORAGE_TYPE, TAG_WORD}, {"union", SYN_STORAGE_TYPE, TAG_WORD},                                      \
    {"typedef", SYN_STORAGE_TYPE, TYPEDEF_WORD}, {"goto", SYN_CONTROL, GOTO_WORD},                                      \
    {"break", SYN_CONTROL, NO_ROLE}, {"continue", SYN_CONTROL, NO_ROLE},                                                \
    {"do", SYN_REPEAT, RESTARTS}, {"for", SYN_REPEAT, CONTROL_WORD}, {"while", SYN_REPEAT, CONTROL_WORD},               \
    {"if", SYN_CONDITIONAL, CONTROL_WORD}, {"else", SYN_CONDITIONAL, RESTARTS},                                         \
    {"switch", SYN_CONDITIONAL, CONTROL_WORD}, {"case", SYN_CONDITIONAL, CASE_WORD},                                    \
    {"default", SYN_CONDITIONAL, DEFAULT_WORD}, {"return", SYN_RETURN, BEFORE_VALUE},                                   \
    {"const", SYN_STORAGE_MODIFIER, MODIFIER}, {"constexpr", SYN_STORAGE_MODIFIER, MODIFIER},                           \
    {"volatile", SYN_STORAGE_MODIFIER, MODIFIER}, {"restrict", SYN_STORAGE_MODIFIER, MODIFIER},                         \
    {"__restrict__", SYN_STORAGE_MODIFIER, MODIFIER}, {"__extension__", SYN_STORAGE_MODIFIER, MODIFIER},                \
    {"_Atomic", SYN_STORAGE_MODIFIER, MODIFIER}, {"_Noreturn", SYN_STORAGE_MODIFIER, MODIFIER},                         \
    {"noreturn", SYN_STORAGE_MODIFIER, MODIFIER},                          \
    {"extern", SYN_STORAGE_MODIFIER, EXTERN_WORD}, {"static", SYN_STORAGE_MODIFIER, MODIFIER},                             \
    {"register", SYN_STORAGE_MODIFIER, MODIFIER}, {"__inline", SYN_STORAGE_MODIFIER, MODIFIER},                         \
    {"__inline__", SYN_STORAGE_MODIFIER, MODIFIER}, {"__forceinline", SYN_STORAGE_MODIFIER, MODIFIER},                  \
    {"thread_local", SYN_STORAGE_MODIFIER, MODIFIER}, {"__thread", SYN_STORAGE_MODIFIER, MODIFIER},                     \
    {"alignas", SYN_STORAGE_MODIFIER, MODIFIER}, {"_Alignas", SYN_STORAGE_MODIFIER, MODIFIER},                          \
    {"__attribute__", UI_TEXT, ATTRIBUTE_WORD}, {"__attribute", UI_TEXT, ATTRIBUTE_WORD}, {"__declspec", UI_TEXT, ATTRIBUTE_WORD},        \
    {"signed", SYN_TYPE_BUILTIN, TYPE_WORD}, {"unsigned", SYN_TYPE_BUILTIN, TYPE_WORD},                                 \
    {"long", SYN_TYPE_BUILTIN, TYPE_WORD}, {"short", SYN_TYPE_BUILTIN, TYPE_WORD},                                      \
    {"bool", SYN_TYPE_BUILTIN, TYPE_WORD}, {"char", SYN_TYPE_BUILTIN, TYPE_WORD},                                       \
    {"int", SYN_TYPE_BUILTIN, TYPE_WORD}, {"float", SYN_TYPE_BUILTIN, TYPE_WORD},                                       \
    {"double", SYN_TYPE_BUILTIN, TYPE_WORD}, {"void", SYN_TYPE_BUILTIN, TYPE_WORD},                                     \
    {"size_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"ssize_t", SYN_TYPE_BUILTIN, TYPE_WORD},                                  \
    {"ptrdiff_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"intptr_t", SYN_TYPE_BUILTIN, TYPE_WORD},                              \
    {"uintptr_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"charptr_t", SYN_TYPE_BUILTIN, TYPE_WORD},                             \
    {"nullptr_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"max_align_t", SYN_TYPE_BUILTIN, TYPE_WORD},                           \
    {"int8_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"int16_t", SYN_TYPE_BUILTIN, TYPE_WORD},                                  \
    {"int32_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"int64_t", SYN_TYPE_BUILTIN, TYPE_WORD},                                 \
    {"uint8_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"uint16_t", SYN_TYPE_BUILTIN, TYPE_WORD},                                \
    {"uint32_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"uint64_t", SYN_TYPE_BUILTIN, TYPE_WORD},                               \
    {"char8_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"char16_t", SYN_TYPE_BUILTIN, TYPE_WORD},                                \
    {"char32_t", SYN_TYPE_BUILTIN, TYPE_WORD}, {"char64_t", SYN_TYPE_BUILTIN, TYPE_WORD},                               \
    {"true", SYN_BOOLEAN, VALUE_WORD}, {"false", SYN_BOOLEAN, VALUE_WORD},                                              \
    {"TRUE", SYN_BOOLEAN, VALUE_WORD}, {"FALSE", SYN_BOOLEAN, VALUE_WORD},                                              \
    {"NULL", null, VALUE_WORD}, {"nullptr", null, VALUE_WORD}

static const Word c_words[] = {
    C_WORDS(SYN_CONSTANT),
    {"inline", SYN_STORAGE_MODIFIER, MODIFIER},
};

static const Word cpp_words[] = {
    C_WORDS(SYN_CONSTANT_BUILTIN),
    {"inline", SYN_KEYWORD, MODIFIER}, {"_Nonnull", SYN_STORAGE_MODIFIER, MODIFIER}, {"explicit", SYN_KEYWORD, MODIFIER}, {"friend", SYN_KEYWORD, MODIFIER},
    {"virtual", SYN_KEYWORD, MODIFIER}, {"private", SYN_KEYWORD, ACCESS_WORD}, {"protected", SYN_KEYWORD, ACCESS_WORD},
    {"public", SYN_KEYWORD, ACCESS_WORD}, {"override", SYN_KEYWORD, AFTER_FUNCTION}, {"final", SYN_KEYWORD, AFTER_FUNCTION},
    {"this", SYN_VARIABLE_BUILTIN, VALUE_WORD}, {"auto", SYN_TYPE, TYPE_WORD}, {"decltype", SYN_TYPE, TYPE_WORD},
    {"static_assert", SYN_FUNCTION_SPECIAL, BEFORE_VALUE},
    {"static_cast", SYN_KEYWORD, CAST_WORD}, {"dynamic_cast", SYN_KEYWORD, CAST_WORD},
    {"reinterpret_cast", SYN_KEYWORD, CAST_WORD}, {"const_cast", SYN_KEYWORD, CAST_WORD},
    {"co_await", SYN_KEYWORD, BEFORE_VALUE}, {"co_return", SYN_KEYWORD, BEFORE_VALUE}, {"co_yield", SYN_KEYWORD, BEFORE_VALUE},
    {"concept", SYN_KEYWORD, TYPE_WORD}, {"delete", SYN_KEYWORD, BEFORE_VALUE}, {"new", SYN_KEYWORD, NEW_WORD},
    {"operator", SYN_KEYWORD, OPERATOR_WORD}, {"requires", SYN_KEYWORD, REQUIRES_WORD}, {"using", SYN_KEYWORD, USING_WORD},
    {"catch", SYN_EXCEPTION, CATCH_WORD}, {"noexcept", SYN_EXCEPTION, MODIFIER}, {"throw", SYN_EXCEPTION, BEFORE_VALUE},
    {"try", SYN_EXCEPTION, RESTARTS},
    {"and", SYN_KEYWORD_OPERATOR, BEFORE_VALUE}, {"and_eq", SYN_KEYWORD_OPERATOR, BEFORE_VALUE},
    {"bitor", SYN_KEYWORD_OPERATOR, BEFORE_VALUE}, {"bitand", SYN_KEYWORD_OPERATOR, BEFORE_VALUE},
    {"not", SYN_KEYWORD_OPERATOR, BEFORE_VALUE}, {"not_eq", SYN_KEYWORD_OPERATOR, BEFORE_VALUE},
    {"or", SYN_KEYWORD_OPERATOR, BEFORE_VALUE}, {"or_eq", SYN_KEYWORD_OPERATOR, BEFORE_VALUE},
    {"xor", SYN_KEYWORD_OPERATOR, BEFORE_VALUE}, {"xor_eq", SYN_KEYWORD_OPERATOR, BEFORE_VALUE},
    {"class", SYN_STORAGE_TYPE, TAG_WORD}, {"namespace", SYN_STORAGE_TYPE, NAMESPACE_WORD},
    {"typename", SYN_STORAGE_TYPE, TYPENAME_WORD}, {"template", SYN_STORAGE_TYPE, TEMPLATE_WORD},
    {"constinit", SYN_STORAGE_MODIFIER, MODIFIER}, {"consteval", SYN_STORAGE_MODIFIER, MODIFIER},
    {"mutable", SYN_STORAGE_MODIFIER, MODIFIER},
};

static WordList c_list = {c_words, sizeof c_words / sizeof *c_words, {0}, false};
static WordList cpp_list = {cpp_words, sizeof cpp_words / sizeof *cpp_words, {0}, false};

// ---- Tokens

// A sign of one character is itself. These are the others.
enum {
    NOTHING = 0,
    NAME = 128,
    KEYWORD,
    VALUE,      // a number, a string or a character
    SCOPE,      // ::
    ARROW,      // ->
    AND_AND,    // &&
    DOTS,       // ...
    OPERATOR,   // any other
    LAMBDA_END, // the ] of [this]
};

typedef struct {
    short start, end;
    unsigned char kind;
    unsigned char role; // of a keyword
} Token;

#define MAX_TOKENS 2000

// The line being worked on.
static struct {
    CState *state;
    const char *text;
    int len;
    unsigned char *styles;
    bool cpp;
    Token tokens[MAX_TOKENS + 1]; // one of kind NOTHING comes after the last
    int count;
    int angle;          // the token < that opens a template, once known
    Level next_paren;   // what the next ( is, once known
    bool opens_function; // the last { did
    int asked;          // the place of the bracket that c_bracket_use asks about, or -1
    BracketUse answer;
} line;

static void style(int from, int to, StyleName name)
{
    paint(line.styles, from, to, name);
}

static void style_token(int i, StyleName name)
{
    style(line.tokens[i].start, line.tokens[i].end, name);
}

static void add_token(int start, int end, int kind, int role)
{
    if (line.count < MAX_TOKENS)
        line.tokens[line.count++] = (Token){start, end, kind, role};
}

static char char_at(int at)
{
    return at < line.len ? line.text[at] : '\0';
}

static int skip(int at, int kinds)
{
    while (at < line.len && IS(line.text[at], kinds))
        at++;
    return at;
}

static bool starts(int at, const char *with)
{
    int len = strlen(with);
    return line.len - at >= len && memcmp(line.text + at, with, len) == 0;
}

static int find(int at, const char *what)
{
    while (at < line.len && !starts(at, what))
        at++;
    return at;
}

static bool ends_in_backslash(void)
{
    return line.len > 0 && line.text[line.len - 1] == '\\';
}

// A comment that may go on in the next line. `from` is where it starts, and
// `at` where to look for its end.
static int read_block_comment(int from, int at)
{
    at = find(at, "*/");
    bool ends = at < line.len;
    line.state->inside = ends ? CODE : BLOCK_COMMENT;
    at = ends ? at + 2 : line.len;
    paint_comment(line.styles, line.text, from, at);
    return at;
}

static int read_line_comment(int from)
{
    line.state->inside = ends_in_backslash() ? LINE_COMMENT : CODE;
    paint_comment(line.styles, line.text, from, line.len);
    return line.len;
}

static int escape_length(int at)
{
    int most = 1, kinds = 0;
    char c = char_at(at + 1);
    if (IS(c, DIGIT)) {
        most = 3;
        kinds = DIGIT;
    } else if (c == 'x' || c == 'u' || c == 'U') {
        most = c == 'U' ? 9 : 5;
        kinds = HEX;
    }
    int len = 1;
    while (len < most && IS(char_at(at + 1 + len), kinds))
        len++;
    return 1 + len;
}

// `at` is after the opening quote, or at the start of a line it goes on in.
static int read_string(int at, char quote, StyleName name)
{
    line.state->inside = CODE;
    while (at < line.len && line.text[at] != quote) {
        if (line.text[at] != '\\') {
            line.styles[at++] = name;
            continue;
        }
        if (at + 1 == line.len) {
            line.styles[at] = name;
            line.state->inside = quote == '"' ? STRING : CODE;
            return line.len;
        }
        int len = escape_length(at);
        style(at, at + len, SYN_ESCAPE);
        at += len;
    }
    if (at < line.len)
        line.styles[at++] = name;
    return at;
}

static int read_raw_string(int at)
{
    CState *s = line.state;
    s->inside = RAW_STRING;
    for (; at < line.len; at++) {
        int quote = at + 1 + s->raw_mark_len;
        bool ends = line.text[at] == ')' && quote < line.len && line.text[quote] == '"' && memcmp(line.text + at + 1, s->raw_mark, s->raw_mark_len) == 0;
        if (ends) {
            line.styles[at] = SYN_BRACKET;
            style(at + 1, quote + 1, SYN_STRING);
            memset(s->raw_mark, 0, sizeof s->raw_mark);
            s->raw_mark_len = 0;
            s->inside = CODE;
            return quote + 1;
        }
        line.styles[at] = SYN_STRING;
    }
    return at;
}

// `at` is after R". Gives `at` back when it is no raw string after all.
static int start_raw_string(int start, int at)
{
    int open = at;
    while (open < line.len && open - at < MAX_RAW_MARK && line.text[open] != '(')
        open++;
    if (char_at(open) != '(')
        return at;
    line.state->raw_mark_len = open - at;
    memcpy(line.state->raw_mark, line.text + at, open - at);
    style(start, open, SYN_STRING);
    line.styles[open] = SYN_BRACKET;
    return read_raw_string(open + 1);
}

static int read_digits(int at, int kinds)
{
    while (IS(char_at(at), kinds) || char_at(at) == '\'' || char_at(at) == '.')
        at++;
    return at;
}

// The - or + of a number is part of it, unless something comes before that it
// can be taken from or added to.
static bool is_sign_of_number(int at)
{
    char c = line.text[at], next = char_at(at + 1);
    bool has_digit = IS(next, DIGIT) || (next == '.' && IS(char_at(at + 2), DIGIT));
    if ((c != '-' && c != '+') || !has_digit)
        return false;
    int before = line.count > 0 ? line.tokens[line.count - 1].kind : line.state->last;
    if (at >= 2 && line.text[at - 1] == line.text[at - 2] && (line.text[at - 1] == '+' || line.text[at - 1] == '-'))
        return false; // i++-1
    if (before == ')' && line.count > 1) {
        const Token *inside = &line.tokens[line.count - 2];
        return inside->kind == '*' || (inside->kind == KEYWORD && inside->role == TYPE_WORD); // a cast
    }
    return before != NAME && before != VALUE && before != ')' && before != ']' && before != '}';
}

static int read_number(int start)
{
    int first = start + !IS(line.text[start], DIGIT), at = first;
    char second = char_at(first + 1) | 32;
    bool hex = char_at(first) == '0' && second == 'x', binary = char_at(first) == '0' && second == 'b';
    if (line.text[start] == '.')
        first = at = start;
    if (hex || binary)
        at += 2;
    at = read_digits(at, hex ? HEX : DIGIT);
    if ((char_at(at) | 32) == (hex ? 'p' : 'e')) {
        at++;
        at += char_at(at) == '+' || char_at(at) == '-';
        at = read_digits(at, DIGIT);
    }
    while (char_at(at) && strchr("uUlLwWfFbBdDzZ", char_at(at)))
        at++;
    style(start, at, SYN_NUMBER);
    add_token(start, at, VALUE, 0);
    return at;
}

// A name, a keyword or what comes before a string: L"...", R"(...)".
static int read_word(int start)
{
    int at = skip(start, LETTER | DIGIT), len = at - start;
    const char *word = line.text + start;
    char quote = char_at(at);
    if (len <= 3 && (quote == '"' || quote == '\'')) {
        bool raw = word[len - 1] == 'R' && quote == '"' && line.cpp;
        int prefix = len - raw;
        bool known = prefix == 0 || (prefix == 1 && strchr("LuU", word[0])) || (prefix == 2 && memcmp(word, "u8", 2) == 0);
        if (known && len > 0) {
            int from = at + 1, end = raw ? start_raw_string(start, from) : from;
            if (end == from) {
                StyleName name = quote == '"' ? SYN_STRING : SYN_CHARACTER;
                style(start, from, name);
                end = read_string(from, quote, name);
            }
            add_token(start, end, VALUE, 0);
            return end;
        }
    }
    const Word *known = find_word(line.cpp ? &cpp_list : &c_list, word, len);
    if (known)
        style(start, at, known->style);
    if (known)
        add_token(start, at, known->role == VALUE_WORD ? VALUE : KEYWORD, known->role);
    else
        add_token(start, at, NAME, 0);
    return at;
}

// Two or three characters that mean something else than one by one, or 0.
static int longer_sign(int at)
{
    char c = line.text[at], next = char_at(at + 1);
    switch (c) {
    case ':':
        return next == ':' ? SCOPE : 0;
    case '.':
        return next == '.' && char_at(at + 2) == '.' ? DOTS : 0;
    case '-':
        return next == '>' ? ARROW : next == '-' || next == '=' ? OPERATOR : 0;
    case '&':
        return next == '&' ? AND_AND : next == '=' ? OPERATOR : 0;
    case '+':
    case '|':
    case '<':
        return next == c || next == '=' ? OPERATOR : 0;
    case '=':
    case '!':
    case '>':
    case '*':
    case '/':
    case '%':
    case '^':
        return next == '=' ? OPERATOR : 0;
    }
    return 0;
}

static int read_sign(int at)
{
    static const unsigned char styles[128] = {
        ['('] = SYN_BRACKET, [')'] = SYN_BRACKET, ['['] = SYN_BRACKET, [']'] = SYN_BRACKET, ['{'] = SYN_BRACKET, ['}'] = SYN_BRACKET,
        [','] = SYN_DELIMITER, ['.'] = SYN_DELIMITER, [';'] = SYN_DELIMITER, [':'] = SYN_DELIMITER,
        ['+'] = SYN_OPERATOR, ['-'] = SYN_OPERATOR, ['*'] = SYN_OPERATOR, ['/'] = SYN_OPERATOR, ['%'] = SYN_OPERATOR,
        ['<'] = SYN_OPERATOR, ['>'] = SYN_OPERATOR, ['!'] = SYN_OPERATOR, ['&'] = SYN_OPERATOR, ['|'] = SYN_OPERATOR,
        ['^'] = SYN_OPERATOR, ['~'] = SYN_OPERATOR, ['='] = SYN_OPERATOR, ['?'] = SYN_OPERATOR,
    };
    int c = line.text[at], kind = longer_sign(at), end = at + 2;
    if (kind == 0) {
        bool is_plain_operator = c == '+' || c == '-' || c == '/' || c == '%' || c == '!' || c == '|' || c == '^';
        kind = is_plain_operator ? OPERATOR : c;
        end = at + 1;
    } else if (kind == DOTS || (c == '<' && char_at(at + 2) == (char_at(at + 1) == '=' ? '>' : '='))) {
        end = at + 3; // ... <=> <<=
    }
    paint(line.styles, at, end, kind == DOTS ? SYN_PUNCTUATION : kind == ARROW ? SYN_DELIMITER : styles[c]);
    add_token(at, end, kind, 0);
    return end;
}

static void read_tokens(int at)
{
    while (at < line.len) {
        char c = line.text[at];
        if (IS(c, SPACE))
            at++;
        else if (starts(at, "/*"))
            at = read_block_comment(at, at + 2);
        else if (starts(at, "//"))
            at = read_line_comment(at);
        else if (IS(c, LETTER))
            at = read_word(at);
        else if (IS(c, DIGIT) || (c == '.' && IS(char_at(at + 1), DIGIT)) || is_sign_of_number(at))
            at = read_number(at);
        else if (c == '"' || c == '\'') {
            StyleName name = c == '"' ? SYN_STRING : SYN_CHARACTER;
            line.styles[at] = name;
            int end = read_string(at + 1, c, name);
            add_token(at, end, VALUE, 0);
            at = end;
        } else {
            at = read_sign(at);
        }
    }
}

// ---- Preprocessor lines

static StyleName style_of_name(int i)
{
    const Token *token = &line.tokens[i];
    return is_all_capitals(line.text + token->start, token->end - token->start) ? SYN_CONSTANT : SYN_VARIABLE;
}

static void end_tokens(void)
{
    line.tokens[line.count] = (Token){line.len, line.len, NOTHING, 0};
}

// Names in the expression of #if, or the parameters of a macro.
static void style_plain_names(void)
{
    end_tokens();
    for (int i = 0; i < line.count; i++) {
        const Token *token = &line.tokens[i];
        bool is_defined = token->end - token->start == 7 && memcmp(line.text + token->start, "defined", 7) == 0;
        if (token->kind == NAME)
            style_token(i, is_defined ? SYN_DIRECTIVE : line.tokens[i + 1].kind == '(' ? SYN_FUNCTION : style_of_name(i));
    }
}

static int read_defined_name(int at)
{
    int end = skip(at, LETTER | DIGIT);
    if (char_at(end) != '(') {
        style(at, end, is_all_capitals(line.text + at, end - at) ? SYN_CONSTANT : SYN_VARIABLE);
        return end;
    }
    style(at, end, SYN_FUNCTION_SPECIAL);
    int whole = line.len;
    for (line.len = end; line.len < whole && line.text[line.len - 1] != ')';)
        line.len++;
    read_tokens(end);
    style_plain_names();
    end = line.len;
    line.len = whole;
    return end;
}

static bool is_word(int start, int end, const char *word)
{
    return end - start == (int)strlen(word) && memcmp(line.text + start, word, end - start) == 0;
}

// What a macro stands for has no colours. In C++ it has after a comment, as
// Helix's C++ takes it to end there. Its C takes the comment as part of it.
static void read_macro_text(int at)
{
    for (at = skip(at, SPACE); starts(at, "/*"); at = skip(at, SPACE))
        at = read_block_comment(at, at + 2);
    if (starts(at, "//")) {
        read_line_comment(at);
        return;
    }
    int comment = find(at, "/*");
    bool ends_here = find(comment, "*/") < line.len;
    if (!line.cpp && ends_here)
        comment = line.len;
    if (comment == line.len)
        return;
    if (line.cpp)
        line.state->directive = EXPRESSION;
    read_tokens(comment);
    style_plain_names();
}

// The rest of the line, with `at` past what has been read.
static void read_directive_rest(int at)
{
    switch (line.state->directive) {
    case EXPRESSION:
        read_tokens(at);
        style_plain_names();
        break;
    case INCLUDED:
        at = skip(at, SPACE);
        if (char_at(at) == '<') {
            int end = at;
            while (end < line.len && line.text[end] != '>')
                end++;
            end += end < line.len;
            style(at, end, SYN_STRING);
            at = end;
        }
        read_tokens(at);
        style_plain_names();
        break;
    default:
        read_macro_text(at);
    }
    if (!ends_in_backslash() && line.state->inside != BLOCK_COMMENT)
        line.state->directive = NO_DIRECTIVE;
}

static void read_directive(int hash)
{
    int start = skip(hash + 1, SPACE), end = skip(start, LETTER | DIGIT), at = end;
    style(hash, end, SYN_DIRECTIVE);
    line.state->directive = PLAIN_TEXT;
    if (is_word(start, end, "define"))
        at = read_defined_name(skip(end, SPACE));
    else if (is_word(start, end, "include"))
        line.state->directive = INCLUDED;
    else if (is_word(start, end, "endif") || starts(start, "if") || starts(start, "el"))
        line.state->directive = EXPRESSION;
    read_directive_rest(at);
}

// ---- Where we are

// The innermost open bracket, or the one so many around it.
static Level level_below(int more)
{
    int depth = line.state->depth;
    if (depth > MAX_LEVELS)
        depth = MAX_LEVELS;
    return depth > more ? line.state->levels[depth - more - 1] : TOP;
}

static Level level(void)
{
    return level_below(0);
}

static Stage stage(void)
{
    return line.state->stage & ~IS_TYPEDEF;
}

static void set_stage(Stage stage)
{
    line.state->stage = (line.state->stage & IS_TYPEDEF) | stage;
}

static bool is_brace(Level level)
{
    return level <= VALUES;
}

// `after` is the stage once it closes again.
static void open_level(Level level, Stage inside, int after)
{
    CState *s = line.state;
    if (s->depth < MAX_LEVELS) {
        s->levels[s->depth] = level;
        s->stages[s->depth] = after;
    }
    if (s->depth < 255)
        s->depth++;
    s->stage = inside;
    if (is_brace(level) || level == PARAMETERS)
        s->block = TOP;
}

static void close_level(void)
{
    CState *s = line.state;
    if (s->depth == 0)
        return;
    if (--s->depth >= MAX_LEVELS)
        return;
    s->stage = s->stages[s->depth];
    if (s->levels[s->depth] == PARAMETERS)
        s->block = TOP;
    s->levels[s->depth] = s->stages[s->depth] = 0;
}

static void close_angles(void)
{
    while (level() == ANGLES)
        close_level();
}

static bool declares(Level level)
{
    return level == TOP || level == MEMBERS;
}

static bool names_values(void)
{
    Stage now = stage();
    return now == VALUE_NEXT || now == FIRST_VALUE || now == CASE_VALUE;
}

// A value begins, or goes on.
static void in_expression(void)
{
    if (!names_values())
        set_stage(VALUE_NEXT);
}

static int kind_before(int i)
{
    return i > 0 ? line.tokens[i - 1].kind : line.state->last;
}

// ---- Looking ahead

#define FAR_ENOUGH 100

// The > that closes the < at `open`, or -1 when that can't be a template. At
// the end of the line it is the number of tokens.
static int find_close(int open)
{
    int depth = 0;
    for (int i = open; i < open + FAR_ENOUGH; i++) {
        const Token *token = &line.tokens[i];
        if (token->kind == NOTHING)
            return line.count;
        if (token->kind == '<')
            depth++;
        if (token->kind == '>' && --depth == 0)
            return i;
        bool fits = token->kind == NAME || token->kind == VALUE || token->kind == SCOPE || token->kind == DOTS || token->kind == KEYWORD ||
            (token->kind < 128 && strchr("<>,*&()[]=", token->kind));
        int next = line.tokens[i + 1].kind;
        bool is_reference = token->kind == AND_AND && (next == '>' || next == ',' || next == DOTS || next == ')');
        if (!fits && !is_reference)
            return -1;
    }
    return -1;
}

// Whether the < after a name opens a template. Sets `close` as find_close does.
static bool is_template(int angle, int *close)
{
    if (!line.cpp || line.tokens[angle].kind != '<')
        return false;
    *close = find_close(angle);
    if (*close < 0)
        return false;
    int next = *close < line.count ? line.tokens[*close + 1].kind : NOTHING;
    if (*close == line.count)
        return stage() == START || kind_before(angle - 1) == SCOPE || level() == ANGLES || level() == PARAMETERS;
    return next < 128 ? strchr("(){}>,;&*=[:", next) != NULL : next == NAME || next == SCOPE || next == AND_AND || next == DOTS || next == KEYWORD;
}

// Past what comes after a name in a type: ::more and <...>.
static int skip_type_name(int i)
{
    int close;
    for (;;) {
        if (is_template(i + 1, &close))
            i = close < line.count ? close : line.count - 1;
        else if (line.tokens[i + 1].kind == SCOPE && line.tokens[i + 2].kind == NAME)
            i += 2;
        else
            return i + 1;
    }
}

static bool is_modifier(int i)
{
    return line.tokens[i].kind == KEYWORD && line.tokens[i].role == MODIFIER;
}

static bool is_pointer_sign(int i)
{
    int kind = line.tokens[i].kind;
    return kind == '*' || (line.cpp && (kind == '&' || kind == AND_AND));
}

// (*name)( or (MACRO *name)(
static bool is_function_pointer(int i)
{
    int star = line.tokens[i + 1].kind == NAME ? i + 2 : i + 1;
    if (line.tokens[i].kind != '(' || star + 3 > line.count || line.tokens[star].kind != '*')
        return false;
    return line.tokens[star + 1].kind == NAME && line.tokens[star + 2].kind == ')' && line.tokens[star + 3].kind == '(';
}

// Whether the name here is the type of something declared: Type name, or
// Type *name. That last one could also be a multiplication, but isn't at the
// start of a statement.
static bool begins_declaration(int i)
{
    int next = skip_type_name(i);
    if (next >= line.count)
        return declares(level());
    if (line.tokens[next].kind == KEYWORD) {
        int role = line.tokens[next].role;
        return role == MODIFIER || role == OPERATOR_WORD || role == TYPE_WORD || role == TAG_WORD;
    }
    if (line.tokens[next].kind == NAME || is_function_pointer(next))
        return true;
    if (!is_pointer_sign(next))
        return false;
    while (is_pointer_sign(next) || is_modifier(next))
        next++;
    int kind = line.tokens[next].kind, after = line.tokens[next + 1].kind;
    if (kind == KEYWORD && line.tokens[next].role == OPERATOR_WORD)
        return true;
    if (kind != NAME)
        return false;
    if (level() == CONTROL)
        return after == '=' || after == ':';
    return after == NOTHING || after == SCOPE || after == '<' || (after < 128 && strchr(";,=([{):", after));
}

// Whether the ( here has only a type in it: (int)x or (Type *)x.
static bool is_cast(int open)
{
    int i = open + 1;
    while (is_modifier(i))
        i++;
    const Token *token = &line.tokens[i];
    if (token->kind == KEYWORD)
        return token->role == TYPE_WORD || token->role == TAG_WORD || token->role == ENUM_WORD || token->role == TYPENAME_WORD;
    if (token->kind != NAME)
        return false;
    i = skip_type_name(i);
    bool pointer = false;
    for (; is_pointer_sign(i) || is_modifier(i); i++)
        pointer = true;
    if (line.tokens[i].kind != ')')
        return false;
    int next = line.tokens[i + 1].kind;
    return pointer || next == NAME || next == VALUE || next == '{' || (next == KEYWORD && line.tokens[i + 1].role == BEFORE_VALUE);
}

// Whether the ( after a name being declared has values in it, as in
// Type name(1, 2), and not parameters.
static bool has_values(int open)
{
    const Token *first = &line.tokens[open + 1];
    if (first->kind == ')' || first->kind == NOTHING || first->kind == KEYWORD || first->kind == DOTS || first->kind == '[')
        return false;
    if (first->kind != NAME)
        return true;
    for (int i = open + 1, depth = 1; depth > 0 && i < line.count; i++) {
        int kind = line.tokens[i].kind;
        depth += (kind == '(') - (kind == ')');
        if (kind == '=' || kind == '[')
            break; // a default, or an array
        if (depth == 1 && (kind == VALUE || kind == OPERATOR || kind == '.' || kind == ARROW))
            return true;
    }
    int next = line.tokens[skip_type_name(open + 1)].kind;
    return !(next == NAME || next == KEYWORD || next == NOTHING || next == ')' || next == ',' || next == '*' || next == '&' || next == AND_AND || next == DOTS);
}

// ---- Names

static void make_key(int i, unsigned char key[2])
{
    const Token *token = &line.tokens[i];
    unsigned hash = 0;
    for (int at = token->start; at < token->end; at++)
        hash = (hash << 5) + hash + (unsigned char)line.text[at];
    hash ^= hash >> 16;
    key[0] = hash >> 8;
    key[1] = hash;
}

static void remember_parameter(int i)
{
    CState *s = line.state;
    if (!line.cpp && s->parameter_count < MAX_PARAMETERS)
        make_key(i, s->parameters[s->parameter_count++]);
}

static void forget_parameters(void)
{
    line.state->parameter_count = 0;
    memset(line.state->parameters, 0, sizeof line.state->parameters);
}

static bool is_parameter(int i)
{
    unsigned char key[2];
    if (line.state->parameter_count == 0)
        return false;
    make_key(i, key);
    for (int n = 0; n < line.state->parameter_count; n++)
        if (memcmp(line.state->parameters[n], key, sizeof key) == 0)
            return true;
    return false;
}

static StyleName style_of_declared(int i)
{
    Level where = level() == DECLARATOR ? level_below(1) : level();
    if (line.state->stage & IS_TYPEDEF)
        return SYN_TYPE;
    if (where == PARAMETERS || where == ANGLES)
        return SYN_PARAMETER;
    return where == MEMBERS ? SYN_MEMBER : style_of_name(i);
}

static void declare_name(int i)
{
    int next = line.tokens[i + 1].kind, close;
    if (line.cpp && is_template(i + 1, &close)) {
        bool is_function = close < line.count && line.tokens[close + 1].kind == '(';
        style_token(i, is_function ? SYN_FUNCTION : SYN_TYPE);
        line.angle = i + 1;
        if (is_function) {
            set_stage(AFTER_NAME);
            line.next_paren = PARAMETERS;
        }
        return;
    }
    bool begins_body = line.state->block == MEMBERS && (next == '{' || next == ':');
    if ((next == NAME && level() != PARAMETERS) || begins_body) {
        style_token(i, SYN_TYPE); // a macro stood before the type
        return;
    }
    set_stage(AFTER_NAME);
    line.state->block = TOP;
    if (next == '(' && !(level() == BLOCK && has_values(i + 1))) {
        style_token(i, SYN_FUNCTION);
        line.next_paren = PARAMETERS;
        return;
    }
    // As Helix does: parameters like Type *name = 0 and Type... name are plain.
    int before = kind_before(i);
    bool is_plain = line.cpp && (before == DOTS || (next == '=' && (before == '*' || before == '&' || before == AND_AND)));
    StyleName declared = is_plain ? style_of_name(i) : style_of_declared(i);
    style_token(i, declared);
    if (declared == SYN_PARAMETER)
        remember_parameter(i);
}

// A name whose value is used.
static void use_name(int i)
{
    int before = kind_before(i), next = line.tokens[i + 1].kind, close;
    in_expression();
    if (is_parameter(i)) {
        style_token(i, SYN_PARAMETER);
        line.next_paren = next == '(' ? ARGUMENTS : line.next_paren;
        return;
    }
    if (is_template(i + 1, &close)) {
        bool is_call = close < line.count && line.tokens[close + 1].kind == '(';
        style_token(i, is_call ? SYN_FUNCTION : SYN_TYPE);
        line.angle = i + 1;
        line.next_paren = is_call ? ARGUMENTS : PARENS;
        return;
    }
    if (next == '(') {
        style_token(i, SYN_FUNCTION);
        line.next_paren = ARGUMENTS;
        return;
    }
    bool is_argument = level() == ARGUMENTS && (before == '(' || before == ',') && (next == ')' || next == ',');
    bool is_type = line.cpp && next == '{';
    style_token(i, is_type ? SYN_TYPE : is_argument ? SYN_VARIABLE : style_of_name(i));
}

static void start_with_name(int i)
{
    int next = line.tokens[i + 1].kind, close;
    switch (level()) {
    case VARIANTS:
        style_token(i, SYN_VARIANT);
        set_stage(VALUE_NEXT);
        return;
    case PARAMETERS:
    case ANGLES:
    case CAST: {
        bool is_value = next == OPERATOR || (next == '(' && !is_function_pointer(i + 1));
        if (is_value) {
            use_name(i);
            return;
        }
        style_token(i, SYN_TYPE);
        set_stage(AFTER_TYPE);
        if (is_template(i + 1, &close))
            line.angle = i + 1;
        return;
    }
    default:
        break;
    }
    if (next == ':' && level() == BLOCK) {
        style_token(i, SYN_LABEL);
        return;
    }
    if (begins_declaration(i)) {
        style_token(i, SYN_TYPE);
        set_stage(AFTER_TYPE);
        if (is_template(i + 1, &close))
            line.angle = i + 1;
        return;
    }
    if (next == '(' && declares(level())) {
        style_token(i, level() == MEMBERS ? SYN_CONSTRUCTOR : SYN_FUNCTION);
        set_stage(AFTER_NAME);
        line.next_paren = has_values(i + 1) ? ARGUMENTS : PARAMETERS;
        return;
    }
    use_name(i);
}

static void read_name(int i)
{
    int before = kind_before(i), next = line.tokens[i + 1].kind, close;
    if (level() == ATTRIBUTES) {
        style_token(i, SYN_ATTRIBUTE);
        return;
    }
    bool is_suffix = before == VALUE && i > 0 && line.tokens[i - 1].end == line.tokens[i].start;
    if (is_suffix) {
        style_token(i, UI_TEXT);
        return;
    }
    if (before == '.' || before == ARROW) {
        if (stage() == RESULT_TYPE) {
            style_token(i, SYN_TYPE);
            return;
        }
        bool is_call = next == '(';
        if (is_template(i + 1, &close) && line.tokens[close].kind == '>' && line.tokens[close + 1].kind == '(') {
            line.angle = i + 1;
            is_call = true;
        }
        style_token(i, is_call ? SYN_FUNCTION : SYN_MEMBER);
        in_expression();
        if (is_call)
            line.next_paren = ARGUMENTS;
        return;
    }
    if (next == SCOPE) {
        style_token(i, SYN_NAMESPACE);
        return;
    }
    switch (stage()) {
    case START:
        start_with_name(i);
        break;
    case AFTER_TYPE:
        if (level() == DECLARATOR && next == '*')
            style_token(i, SYN_TYPE); // a macro, as in (WINAPI *name)(int)
        else
            declare_name(i);
        break;
    case AFTER_NAME:
        // What came before was a macro: Type *EXPORTED name(int).
        if (declares(level()) && next == '(')
            declare_name(i);
        else
            use_name(i);
        break;
    case TAG_NAME:
        style_token(i, SYN_TYPE);
        if (is_template(i + 1, &close))
            line.angle = i + 1;
        set_stage(AFTER_TYPE);
        break;
    case SPACE_NAME:
        style_token(i, SYN_NAMESPACE);
        break;
    case USING_NAME:
        style_token(i, next == '=' ? SYN_TYPE : style_of_name(i));
        break;
    case LABEL_NAME:
        style_token(i, SYN_LABEL);
        break;
    case NEW_TYPE:
        style_token(i, SYN_TYPE);
        if (is_template(i + 1, &close))
            line.angle = i + 1;
        else
            set_stage(VALUE_NEXT);
        line.next_paren = ARGUMENTS;
        break;
    case BASES:
    case RESULT_TYPE:
        style_token(i, SYN_TYPE);
        if (is_template(i + 1, &close))
            line.angle = i + 1;
        break;
    case INITIALIZERS:
        style_token(i, SYN_MEMBER);
        if (is_template(i + 1, &close)) {
            style_token(i, SYN_FUNCTION);
            line.angle = i + 1;
        }
        line.next_paren = ARGUMENTS;
        break;
    default:
        use_name(i);
    }
}

// ---- Keywords

// The name of an operator: operator==, operator(), operator bool. Gives its
// last token.
static int read_operator_name(int i)
{
    int next = line.tokens[i + 1].kind, after = line.tokens[i + 2].kind;
    set_stage(AFTER_NAME);
    line.next_paren = PARAMETERS;
    if ((next == '(' && after == ')') || (next == '[' && after == ']')) {
        style_token(i + 1, SYN_OPERATOR);
        style_token(i + 2, SYN_OPERATOR);
        return i + 2;
    }
    while (line.tokens[i + 1].kind != NOTHING && line.tokens[i + 1].kind != '(') {
        i++;
        if (line.tokens[i].kind == NAME)
            style_token(i, SYN_TYPE);
    }
    return i;
}

// Gives the last token it took.
static int read_keyword(int i)
{
    const Token *token = &line.tokens[i];
    int next = line.tokens[i + 1].kind;
    switch ((Role)token->role) {
    case TYPE_WORD:
        if (stage() == START || stage() == TAG_NAME)
            set_stage(AFTER_TYPE);
        if (stage() == NEW_TYPE)
            set_stage(VALUE_NEXT);
        break;
    case TAG_WORD:
        if (is_brace(level()))
            line.state->block = MEMBERS;
        set_stage(TAG_NAME);
        break;
    case ENUM_WORD:
        if (is_brace(level()))
            line.state->block = VARIANTS;
        set_stage(TAG_NAME);
        if (line.tokens[i + 1].kind == KEYWORD && line.tokens[i + 1].role == TAG_WORD)
            return i + 1;
        break;
    case TYPENAME_WORD:
        set_stage(level() == ANGLES && next == NAME ? TAG_NAME : START);
        break;
    case NAMESPACE_WORD:
        line.state->block = BLOCK; // anything but TOP, which is none
        set_stage(SPACE_NAME);
        break;
    case TEMPLATE_WORD:
        line.angle = next == '<' ? i + 1 : 0;
        break;
    case TYPEDEF_WORD:
        line.state->stage |= IS_TYPEDEF;
        break;
    case USING_WORD:
        set_stage(USING_NAME);
        break;
    case CASE_WORD:
        set_stage(CASE_VALUE);
        break;
    case DEFAULT_WORD:
        if (next == ':')
            set_stage(CASE_VALUE);
        else
            style_token(i, line.cpp ? SYN_KEYWORD : SYN_CONDITIONAL);
        break;
    case GOTO_WORD:
        set_stage(LABEL_NAME);
        break;
    case NEW_WORD:
        set_stage(NEW_TYPE);
        break;
    case CONTROL_WORD:
        line.next_paren = CONTROL;
        break;
    case CATCH_WORD:
    case REQUIRES_WORD:
        line.next_paren = PARAMETERS;
        break;
    case RESTARTS:
        set_stage(START);
        break;
    case OPERATOR_WORD:
        return read_operator_name(i);
    case CAST_WORD:
        in_expression();
        line.angle = next == '<' ? i + 1 : 0;
        line.next_paren = ARGUMENTS;
        break;
    case BEFORE_VALUE:
        in_expression();
        line.next_paren = PARENS;
        break;
    case AFTER_FUNCTION: {
        bool is_name = stage() != AFTER_NAME && !(stage() == AFTER_TYPE && line.state->block == MEMBERS);
        if (is_name)
            read_name(i);
        break;
    }
    case ATTRIBUTE_WORD:
        line.next_paren = PARENS;
        break;
    case EXTERN_WORD:
        if (next == VALUE)
            style_token(i, UI_TEXT);
        break;
    default:
        break;
    }
    return i;
}

// ---- Signs

static void open_paren(int i)
{
    int before = kind_before(i);
    Level kind = line.next_paren;
    int now = line.state->stage;
    line.next_paren = TOP;
    if (kind == TOP) {
        bool more_parameters = before == ')' && (stage() == AFTER_NAME || stage() == AFTER_TYPE);
        if (more_parameters || before == LAMBDA_END)
            kind = PARAMETERS;
        else if (stage() == AFTER_TYPE)
            kind = DECLARATOR;
        else if (is_cast(i))
            kind = CAST;
        else
            kind = PARENS;
    } else if (kind == PARENS && is_cast(i)) {
        kind = CAST;
    }
    switch (kind) {
    case CONTROL:
        open_level(CONTROL, START, START);
        break;
    case PARAMETERS:
        if (line.state->depth == 0)
            forget_parameters();
        open_level(PARAMETERS, START, now);
        break;
    case CAST:
        open_level(CAST, START, now);
        break;
    case DECLARATOR:
        open_level(DECLARATOR, AFTER_TYPE | (now & IS_TYPEDEF), AFTER_NAME | (now & IS_TYPEDEF));
        break;
    default:
        if (stage() == START)
            now = VALUE_NEXT;
        open_level(kind, VALUE_NEXT, now);
    }
}

static void open_brace(int i)
{
    int before = kind_before(i), now = line.state->stage;
    line.opens_function = false;
    close_angles();
    switch (line.state->block) {
    case MEMBERS:
        open_level(MEMBERS, START, AFTER_TYPE | (now & IS_TYPEDEF));
        return;
    case VARIANTS:
        open_level(VARIANTS, START, AFTER_TYPE | (now & IS_TYPEDEF));
        return;
    case BLOCK:
        open_level(TOP, START, START);
        return;
    }
    bool after_function = before == ')' || before == KEYWORD || before == '}' || before == '&' || before == AND_AND || before == NOTHING;
    switch (stage()) {
    case START:
        open_level(before == VALUE && declares(level()) ? TOP : BLOCK, START, START);
        return;
    case RESULT_TYPE:
        line.opens_function = true;
        open_level(BLOCK, START, names_values() ? now : START);
        return;
    case AFTER_NAME:
    case INITIALIZERS:
        if (after_function) {
            line.opens_function = true;
            open_level(BLOCK, START, START);
            return;
        }
        break;
    default:
        if (line.cpp && names_values() && (before == ')' || before == LAMBDA_END)) {
            open_level(BLOCK, START, now); // of a lambda
            return;
        }
    }
    open_level(VALUES, VALUE_NEXT, now);
}

static void close_brace(void)
{
    while (line.state->depth > 0 && !is_brace(level()))
        close_level();
    close_level();
}

// ) or ]
static void close_bracket(void)
{
    close_angles();
    if (!is_brace(level()))
        close_level();
}

static void read_comma(void)
{
    Stage now = stage();
    switch (level()) {
    case PARAMETERS:
    case ANGLES:
    case CAST:
    case VARIANTS:
        line.state->stage = START;
        break;
    case TOP:
    case MEMBERS:
    case BLOCK:
    case CONTROL:
        if (now == AFTER_NAME || now == FIRST_VALUE)
            set_stage(AFTER_TYPE);
        break;
    default:
        set_stage(VALUE_NEXT);
    }
}

static void read_colon(int i)
{
    CState *s = line.state;
    int before = kind_before(i);
    if (s->ternaries > 0) {
        s->ternaries--;
        style_token(i, SYN_OPERATOR);
    } else if (stage() == AFTER_TYPE && (s->block == MEMBERS || s->block == VARIANTS)) {
        set_stage(BASES);
    } else if (stage() == CASE_VALUE || stage() == START) {
        s->stage = START;
    } else if (stage() == AFTER_NAME && line.cpp && (before == ')' || before == KEYWORD || before == NOTHING)) {
        set_stage(INITIALIZERS);
    } else {
        set_stage(level() == CONTROL ? VALUE_NEXT : FIRST_VALUE);
    }
}

static void read_equals(void)
{
    Stage now = stage();
    if (now == USING_NAME)
        set_stage(NEW_TYPE);
    else if (level() == ANGLES && now == AFTER_TYPE)
        set_stage(START);
    else
        set_stage(now == AFTER_NAME && level() != PARAMETERS && level() != ANGLES ? FIRST_VALUE : VALUE_NEXT);
}

static void open_square(int i)
{
    int before = kind_before(i), now = line.state->stage;
    if (line.cpp && line.tokens[i + 1].kind == '[' && line.tokens[i + 1].start == line.tokens[i].end) {
        open_level(ATTRIBUTES, START, now);
        return;
    }
    if (level() == ATTRIBUTES) {
        open_level(ATTRIBUTES, START, now);
        return;
    }
    bool follows_value = before == NAME || before == VALUE || before == ')' || before == ']' || before == KEYWORD;
    if (before == KEYWORD && i > 0 && line.tokens[i - 1].role == BEFORE_VALUE)
        follows_value = false;
    open_level(line.cpp && !follows_value ? CAPTURE : SQUARE, VALUE_NEXT, now == START ? VALUE_NEXT : now);
}

// Whether we are after the ) of a function being declared.
static bool follows_method(void)
{
    return line.cpp && stage() == AFTER_NAME && declares(level());
}

// Gives the last token it took.
static int read_sign_token(int i)
{
    int kind = line.tokens[i].kind;
    switch (kind) {
    case '(':
        open_paren(i);
        break;
    case ')':
        close_bracket();
        break;
    case '[':
        open_square(i);
        break;
    case ']':
        if (level() == CAPTURE)
            line.tokens[i].kind = LAMBDA_END;
        close_bracket();
        break;
    case '{':
        open_brace(i);
        break;
    case '}':
        close_brace();
        if (line.state->depth == 0)
            forget_parameters();
        break;
    case '<':
        if (line.angle == i && i > 0) {
            style_token(i, SYN_BRACKET);
            open_level(ANGLES, START, line.state->stage);
        } else {
            in_expression();
        }
        break;
    case '>':
        if (level() == ANGLES) {
            style_token(i, SYN_BRACKET);
            close_level();
        } else {
            in_expression();
        }
        break;
    case ';':
        close_angles();
        line.state->stage = START;
        line.state->block = TOP;
        line.state->ternaries = 0;
        if (line.state->depth == 0)
            forget_parameters();
        break;
    case ',':
        read_comma();
        break;
    case ':':
        read_colon(i);
        break;
    case '?':
        in_expression();
        if (line.state->ternaries < 255)
            line.state->ternaries++;
        break;
    case '=':
        read_equals();
        break;
    case '*':
    case '&':
    case AND_AND:
        if (follows_method())
            break; // void name() &
        if (stage() == AFTER_TYPE && (kind == '*' || line.cpp))
            style_token(i, SYN_TYPE_BUILTIN);
        else
            in_expression();
        break;
    case '~':
        if (line.cpp && line.tokens[i + 1].kind == NAME && line.tokens[i + 2].kind == '(' && (level() == MEMBERS || kind_before(i) == SCOPE)) {
            style_token(i, SYN_CONSTRUCTOR);
            style_token(i + 1, SYN_CONSTRUCTOR);
            set_stage(AFTER_NAME);
            line.next_paren = PARAMETERS;
            return i + 1;
        }
        in_expression();
        break;
    case ARROW:
        if (stage() == AFTER_NAME && (kind_before(i) == ')' || follows_method()))
            set_stage(RESULT_TYPE);
        break;
    case OPERATOR:
        in_expression();
        break;
    }
    return i;
}

static BracketUse use_of_level(void)
{
    switch (level()) {
    case MEMBERS:
        return CLASS_BODY;
    case VARIANTS:
        return ENUM_BODY;
    case BLOCK:
        return line.opens_function ? FUNCTION_BODY : OTHER_USE;
    case VALUES:
        return VALUE_LIST;
    case ARGUMENTS:
    case PARAMETERS:
        return ARGUMENT_LIST;
    case PARENS:
        return EXPRESSION_PARENS;
    case DECLARATOR:
        return DECLARATOR_PARENS;
    default:
        return OTHER_USE;
    }
}

static void read_statements(void)
{
    end_tokens();
    line.angle = -1;
    line.next_paren = TOP;
    // A macro that makes a whole function often has no ; after it.
    bool after_macro = level() == TOP && stage() == AFTER_NAME && line.state->last == ')';
    int first = line.tokens[0].kind;
    if (after_macro && line.tokens[0].start == 0 && (first == NAME || (first == KEYWORD && !(line.cpp && is_modifier(0)))))
        line.state->stage = START;
    for (int i = 0; i < line.count; i++) {
        switch (line.tokens[i].kind) {
        case NAME:
            read_name(i);
            break;
        case KEYWORD:
            i = read_keyword(i);
            break;
        case VALUE:
            // extern "C" has one too, and is no expression.
            if (stage() != START || !declares(level()))
                in_expression();
            break;
        default: {
            bool is_asked = line.tokens[i].start == line.asked;
            i = read_sign_token(i);
            if (is_asked)
                line.answer = use_of_level();
        }
        }
    }
    if (line.count > 0)
        line.state->last = line.tokens[line.count - 1].kind;
}

// ---- A line

static void highlight(LineState *state, const char *text, int len, unsigned char *styles, bool cpp)
{
    line.state = &state->c;
    line.text = text;
    line.len = len;
    line.styles = styles;
    line.cpp = cpp;
    line.count = 0;
    line.answer = OTHER_USE;
    style(0, len, UI_TEXT);
    int at = 0;
    switch (line.state->inside) {
    case BLOCK_COMMENT:
        at = read_block_comment(0, 0);
        break;
    case LINE_COMMENT:
        at = read_line_comment(0);
        break;
    case STRING:
        at = read_string(0, '"', SYN_STRING);
        break;
    case RAW_STRING:
        at = read_raw_string(0);
        break;
    }
    if (line.state->directive) {
        read_directive_rest(at);
        return;
    }
    int first = skip(at, SPACE);
    if (char_at(first) == '#') {
        read_directive(first);
        return;
    }
    read_tokens(at);
    read_statements();
}

void highlight_c(LineState *state, const char *text, int len, unsigned char *styles)
{
    line.asked = -1;
    highlight(state, text, len, styles, false);
}

void highlight_cpp(LineState *state, const char *text, int len, unsigned char *styles)
{
    line.asked = -1;
    highlight(state, text, len, styles, true);
}

BracketUse c_bracket_use(const LineState *before, const char *text, int len, bool is_cpp, int at)
{
    static unsigned char styles[MOST_OF_A_LINE];
    LineState state = *before;
    line.asked = at;
    highlight(&state, text, len, styles, is_cpp);
    return line.answer;
}

LineStart c_line_start(const CState *state)
{
    int depth = state->depth;
    return (LineStart){
        .depth = depth,
        .in_code = state->inside == CODE && state->directive == NO_DIRECTIVE,
        .in_braces = depth > 0 && depth <= MAX_LEVELS && is_brace(state->levels[depth - 1]),
        .in_directive = state->directive != NO_DIRECTIVE,
    };
}
