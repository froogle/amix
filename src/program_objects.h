// The parts of a program that keys select or go to: functions, classes,
// arguments, comments, tests and the entries of lists.
//
// Each is named by its key: f t a c T e.
#ifndef PROGRAM_OBJECTS_H
#define PROGRAM_OBJECTS_H

#include "code_reader.h"

// All of it, and what is inside it. A span from -1 on isn't there.
typedef struct {
    Span around, inside;
} Object;

// Whether programs in this language can have this kind. Assembly has only comments.
bool has_objects(const Document *doc, int kind);

// The smallest one that holds pos, all of it or only the inside.
Span object_round(Document *doc, long pos, int kind, bool around);
// The first that starts after pos, and the last that ends before it.
Span object_after(Document *doc, long pos, int kind);
Span object_before(Document *doc, long pos, int kind);

// ---- For the languages

#define NO_SPAN ((Span){-1, -1})

bool span_holds(Span span, long pos);
// The smaller one that is there.
Span smaller_span(Span a, Span b);
// The innermost pair of brackets or quotes round *from, which goes past it.
bool next_pair_out(Document *doc, long *from, Span *pair);

// ---- functions_c.c and functions_python.c: f, t and T

Span c_object_round(Document *doc, long pos, int kind, bool around);
Span c_object_after(Document *doc, long pos, int kind);
Span c_object_before(Document *doc, long pos, int kind);
// Whether this line belongs to a preprocessor directive.
bool is_directive_line(Reader *reader, long line);
// Whether this { is that of a lambda's body.
bool is_lambda_body(Reader *reader, long open);
// Quick to see: whether this { follows a ) as that of an if or a function does,
// so that it isn't one of values, an enum or a class. After )) it may be.
bool follows_parens(Reader *reader, long open);
// Whether there is a ; in these braces, so that they aren't round values.
bool holds_statements(Reader *reader, long open);

Span python_object_round(Document *doc, long pos, int kind, bool around);
Span python_object_after(Document *doc, long pos, int kind);
Span python_object_before(Document *doc, long pos, int kind);
// How deep the statements are round a run of comments. They are the same for
// all of these, and take a while to find in a long one.
typedef struct {
    bool is_known;
    int before, after; // -1 when there is none
} Surroundings;

// Whether two comments with nothing between them are in the same block.
bool python_comments_go_together(Document *doc, long line, long next_line, Surroundings *round);

#endif
