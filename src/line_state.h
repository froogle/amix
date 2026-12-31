// What a language's highlighter has to remember from one line to the next, and
// how it is called.
#ifndef LINE_STATE_H
#define LINE_STATE_H

#include <stdbool.h>

// A longer line is left plain, and only this much of it counts for the lines
// below, so that no line takes long.
#define MOST_OF_A_LINE 2000

// Only bytes, so that two states are the same when all their bytes are.
#define MAX_LEVELS 24
#define MAX_RAW_MARK 16
#define MAX_PARAMETERS 8

typedef struct {
    unsigned char inside;      // a comment or string that goes on; see Inside
    unsigned char directive;   // this line carries on a preprocessor line
    unsigned char stage;       // how far the statement has got; see Stage
    unsigned char block;       // what the next { opens; see Level
    unsigned char last;        // the sort of the last word or sign
    unsigned char ternaries;   // how many ? still wait for their :
    unsigned char depth;       // of the brackets that are open; may be over MAX_LEVELS
    unsigned char raw_mark_len;
    unsigned char levels[MAX_LEVELS]; // what each open bracket is
    unsigned char stages[MAX_LEVELS]; // the stage to go back to when it closes
    char raw_mark[MAX_RAW_MARK];      // what ends a raw string, after its )
    // The parameters of the C function we are in, as two bytes made from each
    // name. They keep their colour all through it.
    unsigned char parameter_count;
    unsigned char parameters[MAX_PARAMETERS][2];
} CState;

#define MAX_PYTHON_LEVELS 20
#define MAX_PYTHON_SCOPES 8
#define MAX_PYTHON_NAMES 32
#define MAX_PYTHON_IMPORTS 20

typedef struct {
    unsigned char statement; // how it started; see Statement
    unsigned char last;      // what came just before
    unsigned char goes_on;   // after a backslash
    unsigned char depth;
    unsigned char scope_count;
    unsigned char name_count;
    unsigned char levels[MAX_PYTHON_LEVELS];
    unsigned char scopes[MAX_PYTHON_SCOPES][2]; // where each is, and its first name
    unsigned char names[MAX_PYTHON_NAMES][3];
} PythonState;

typedef struct {
    unsigned char in_rem; // between rem and erem all is comment
} M68kState;

typedef union __attribute__((aligned(4))) {
    CState c;
    PythonState python;
    M68kState m68k;
} LineState;

// Gives every byte of the line a style, and turns the state into that of the
// next line. All zero is the state at the start of a file.
typedef void HighlightLine(LineState *state, const char *line, int len, unsigned char *styles);

HighlightLine highlight_c, highlight_cpp, highlight_python, highlight_m68k;

// What is open where a line starts.
typedef struct {
    int depth;      // how many brackets and strings
    bool in_code;   // not in a string, a comment or a preprocessor line
    bool in_braces; // the innermost is a { of C
    bool in_directive; // a preprocessor line goes on here
} LineStart;

LineStart c_line_start(const CState *state);
LineStart python_line_start(const PythonState *state);
LineStart m68k_line_start(const M68kState *state);

// What an opening bracket of C is for.
typedef enum {
    OTHER_USE,
    FUNCTION_BODY,
    CLASS_BODY, // also of a struct or union
    ENUM_BODY,
    ARGUMENT_LIST, // or one of parameters
    VALUE_LIST,
    EXPRESSION_PARENS,
    DECLARATOR_PARENS, // the first in int (*name)(void)
} BracketUse;

// `before` is the state where the line starts, and `at` the place in it.
BracketUse c_bracket_use(const LineState *before, const char *line, int len, bool is_cpp, int at);

#endif
