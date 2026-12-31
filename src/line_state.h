// What a language's highlighter has to remember from one line to the next, and
// how it is called.
#ifndef LINE_STATE_H
#define LINE_STATE_H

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

typedef union __attribute__((aligned(4))) {
    CState c;
} LineState;

// Gives every byte of the line a style, and turns the state into that of the
// next line. All zero is the state at the start of a file.
typedef void HighlightLine(LineState *state, const char *line, int len, unsigned char *styles);

HighlightLine highlight_c, highlight_cpp;

#endif
