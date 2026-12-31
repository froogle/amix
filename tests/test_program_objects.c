// Selecting and going to functions, classes, arguments, comments, tests and
// entries. What is expected here is what Helix does.
#include <stdio.h>
#include <string.h>

#include "buffers.h"
#include "splits.h"
#include "failing.h"
#include "typing.h"

static void functions_of_c(void)
{
    check_c("int a;\nstatic int f(int x)\n{\n  #[r|]#eturn x;\n}\n", "maf", "int a;\n#[static int f(int x)\n{\n  return x;\n}|]#\n");
    check_c("int a;\nstatic int f(int x)\n{\n  #[r|]#eturn x;\n}\n", "mif", "int a;\nstatic int f(int x)\n#[{\n  return x;\n}|]#\n");
    // Its head is part of it, but isn't inside it.
    check_c("int f(int #[x|]#) { }\n", "maf", "#[int f(int x) { }|]#\n");
    check_c("int f(int #[x|]#) { }\n", "mif", "int f(int #[x|]#) { }\n");
    check_c("int a; #[i|]#nt f() { }\n", "maf", "int a; #[int f() { }|]#\n");
    // Not of one.
    check_c("struct a { int #[x|]#; };\nint f() { }\n", "maf", "struct a { int #[x|]#; };\nint f() { }\n");
    check_c("int f();\n#[i|]#nt b;\nint g() { }\n", "maf", "int f();\n#[i|]#nt b;\nint g() { }\n");
    check_c("void f() { if (a) { #[b|]#; } }\n", "maf", "#[void f() { if (a) { b; } }|]#\n");
    // Preprocessor lines, and a macro without a ; after it.
    check_c("#define A 1\nMACRO(1)\nint f(void)\n{ #[a|]#; }\n", "maf", "#define A 1\nMACRO(1)\n#[int f(void)\n{ a; }|]#\n");
    check_c("static\n#if B\nint\n#endif\nf(a, b) { #[a|]#; }\n", "maf", "#[static\n#if B\nint\n#endif\nf(a, b) { a; }|]#\n");
    check_c("#[a|]#;\n#define F() { }\nint f() { }\n", "]f", "a;\n#define F() { }\n#[int f() { }|]#\n");
    // One that isn't finished. Helix takes all there is of it.
    check_c("int f() {\n  #[a|]#;\n", "maf", "int f() {\n  #[a|]#;\n");
}

static void functions_of_cpp(void)
{
    check_cpp("template <class T> static T f(T a) const { #[a|]#; }\n", "maf", "template <class T> #[static T f(T a) const { a; }|]#\n");
    check_cpp("struct S {\n  public: S(int q) : a(q), b{q} { #[x|]#; }\n};\n", "maf", "struct S {\n  public: #[S(int q) : a(q), b{q} { x; }|]#\n};\n");
    check_cpp("struct S { int f() const& noexcept -> int { #[x|]#; } };\n", "maf", "struct S { #[int f() const& noexcept -> int { x; }|]# };\n");
    check_cpp("struct S { int f() MACRO { #[x|]#; } };\n", "maf", "struct S { #[int f() MACRO { x; }|]# };\n");
    check_cpp("extern \"C\" int z() { #[x|]#; }\n", "maf", "extern \"C\" #[int z() { x; }|]#\n");
    // Lambdas.
    check_cpp("int f() { g([&](int a) mutable -> int { return #[a|]#; }); }\n", "maf", "int f() { g(#[[&](int a) mutable -> int { return a; }|]#); }\n");
    check_cpp("int f() { g([] { return #[a|]#; }); }\n", "mif", "int f() { g([] #[{ return a; }|]#); }\n");
    check_cpp("#[;|]#\nA() : a([]{ b; }) { }\n", "]f", ";\n#[A() : a([]{ b; }) { }|]#\n");
}

static void functions_of_python(void)
{
    check_python("@dec\ndef f(a):\n    # one\n    #[x|]# = 1\n\n    # two\n\ny = 2\n", "maf", "@dec\n#[def f(a):\n    # one\n    x = 1\n\n    # two|]#\n\ny = 2\n");
    check_python("@dec\ndef f(a):\n    # one\n    #[x|]# = 1\n\n    # two\n\ny = 2\n", "mif", "@dec\ndef f(a):\n    # one\n    #[x = 1\n\n    # two|]#\n\ny = 2\n");
    check_python("def f(#[a|]#): pass  # c\n    # d\n", "maf", "#[def f(a): pass  # c|]#\n    # d\n");
    check_python("async def f(): x; #[y|]#\nz\n", "mif", "async def f(): #[x; y|]#\nz\n");
    // A comment that goes in less ends it, unless more follows.
    check_python("def f():\n    #[x|]#\n  # c\n    # d\ny\n", "maf", "#[def f():\n    x|]#\n  # c\n    # d\ny\n");
    check_python("def f():\n    #[x|]#\n  # c\n    y\nz\n", "maf", "#[def f():\n    x\n  # c\n    y|]#\nz\n");
    // A head over two lines, and text that only looks like a function.
    check_python("def f(a,\n      b):\n    s = \"\"\"\ndef g():\n\"\"\"\n    return [\n#[1|]#]\n", "maf", "#[def f(a,\n      b):\n    s = \"\"\"\ndef g():\n\"\"\"\n    return [\n1]|]#\n");
    check_python("def f():\n    def g():\n        x\n    #[y|]#\n", "maf", "#[def f():\n    def g():\n        x\n    y|]#\n");
    // Without a body yet.
    check_python("def f(#[a|]#)\nx\n", "maf", "def f(#[a|]#)\nx\n");
    check_python("#[x|]#\ndef f():\ny\n", "]f", "x\n#[def f():|]#\ny\n");
    check_python("def f():\nx#[y|]#\n", "maf", "def f():\nx#[y|]#\n");
}

static void classes(void)
{
    check_c("typedef struct a { int #[x|]#; } b;\n", "mat", "typedef #[struct a { int x; }|]# b;\n");
    check_c("struct a { int #[x|]#; } b;\n", "mit", "struct a #[{ int x; }|]# b;\n");
    check_c("struct a { int x; } #[b|]#;\n", "mat", "struct a { int x; } #[b|]#;\n");
    check_c("struct a b = { #[1|]# };\n", "mat", "struct a b = { #[1|]# };\n");
    check_cpp("enum class E : int { #[A|]# };\n", "mat", "#[enum class E : int { A }|]#;\n");
    check_cpp("template <class T> class S : B<T> { #[x|]#; };\n", "mat", "template <class T> #[class S : B<T> { x; }|]#;\n");
    check_python("class A(B):\n    x = 1\n    def f(self): #[p|]#ass\ny\n", "mat", "#[class A(B):\n    x = 1\n    def f(self): pass|]#\ny\n");
}

static void arguments(void)
{
    check_c("f(a, #[b|]# + g(1, 2), c);\n", "maa", "f(a, #[b + g(1, 2),|]# c);\n");
    check_c("f(a, #[b|]# + g(1, 2), c);\n", "mia", "f(a, #[b + g(1, 2)|]#, c);\n");
    check_c("f(a, \"x,\"#[,|]# c);\n", "mia", "f(a, \"x,\"#[,|]# c);\n");
    check_c("f(h, g(a,#[ |]#b));\n", "maa", "f(h, #[g(a, b)|]#);\n");
    // Comments are arguments, unless they are inside one.
    check_c("f(/* a */ b /* c */, #[d|]# /* e */ + 1);\n", "maa", "f(/* a */ b /* c */, #[d /* e */ + 1|]#);\n");
    check_c("f(/* a */ b #[/|]#* c */, d);\n", "maa", "f(/* a */ b #[/* c */,|]# d);\n");
    // Which brackets have them.
    check_c("#[;|]#if (x) (int)(y); int (*fp)(int); (*p)(a)[2](b);\n", "]a", ";if (x) (int)(y); int (*fp)(#[int|]#); (*p)(a)[2](b);\n");
    check_c("#[;|]#if (x) (int)(y); int (*fp)(int); (*p)(a)[2](b);\n", "2]a", ";if (x) (int)(y); int (*fp)(int); (*p)(#[a|]#)[2](b);\n");
    check_c("#[;|]#if (x) (int)(y); int (*fp)(int); (*p)(a)[2](b);\n", "3]a", ";if (x) (int)(y); int (*fp)(int); (*p)(a)[2](#[b|]#);\n");
    check_cpp("g(a<b, c>(#[3|]#), 4);\n", "2maamaa", "g(a<b, c>(#[3|]#), 4);\n");
    check_python("f(lambda x, y: #[x|]#, b=1)\n", "maa", "f(#[lambda x, y: x,|]# b=1)\n");
    check_python("#[;|]#(1, 2)[3]; f(x for x in y); print(\n  *c)\n", "]a", ";(1, 2)[3]; f(x for x in y); print(\n  #[*c|]#)\n");
}

static void entries(void)
{
    check_c("int a[] = { 1, f(2), { #[4|]#, 5 }, .x = 6 };\n", "mae", "int a[] = { 1, f(2), { #[4|]#, 5 }, .x = 6 };\n");
    check_c("int a[] = { 1, f(#[2|]#), .x = 6 };\n", "mae", "int a[] = { 1, #[f(2)|]#, .x = 6 };\n");
    check_c("enum e { A, B = #[1|]# + 2 };\n", "mie", "enum e { A, B = #[1 + 2|]# };\n");
    check_c("enum e { A, B = #[1|]# + 2 };\n", "mae", "enum e { A, #[B = 1 + 2|]# };\n");
    check_c("enum e { #[A|]#A, B };\n", "mie", "enum e { #[AA|]#, B };\n");
    check_python("x = {\"a\": [1, #[2|]#], \"b\": 3}\n", "mie", "x = {\"a\": #[[1, 2]|]#, \"b\": 3}\n");
    check_python("x = {\"#[a|]#\": [1, 2], \"b\": 3}\n", "mae", "x = {#[\"a\": [1, 2]|]#, \"b\": 3}\n");
    // A comment is one in a list of values, but not in an enum or a dict.
    check_c("#[e|]#num e {\n  A, // first\n  B, // second\n  C\n};\n", "2]e", "enum e {\n  A, // first\n  #[B|]#, // second\n  C\n};\n");
    check_c("enum e { A = 1 /#[*|]# x */, B };\n", "mae", "enum e { A = 1 /#[*|]# x */, B };\n");
    check_c("#[i|]#nt a[] = { 1, // x\n 2 };\n", "2]e", "int a[] = { 1, #[// x|]#\n 2 };\n");
    check_python("#[x|]# = {\n  \"a\": 1,  # one\n  \"b\": 2,\n}\n", "2]e", "x = {\n  \"a\": 1,  # one\n  #[\"b\": 2|]#,\n}\n");
    check_python("#[x|]# = {\n  **a,\n  # one\n}\n", "]e", "#[x|]# = {\n  **a,\n  # one\n}\n");
    check_python("#[x|]# = {1, # x\n 2}\n", "2]e", "x = {1, #[# x|]#\n 2}\n");
    // Preprocessor lines stand between them.
    check_c("#[i|]#nt a[] = {\n  1,\n#ifdef X\n  2,\n#endif\n  3\n};\n", "2]e", "int a[] = {\n  1,\n#ifdef X\n  #[2|]#,\n#endif\n  3\n};\n");
    check_c("int a[] = {\n  1\n#ifdef X\n  , #[2|]#\n#endif\n};\n", "[e]e", "int a[] = {\n  1\n#ifdef X\n  , #[2|]#\n#endif\n};\n");
    check_c("f(a,\n#define Y \\\n 1\n  #[b|]#,\n#endif\n  c);\n", "maa", "f(a,\n#define Y \\\n 1\n  #[b,|]#\n#endif\n  c);\n");
    // After a type in brackets.
    check_c("#[i|]#nt f(void)\n{\n  a = (P){ 1, 2 };\n  return (P){ 3 };\n}\n", "3]e", "int f(void)\n{\n  a = (P){ 1, 2 };\n  return (P){ #[3|]# };\n}\n");
    check_c("g((P){ 1, #[2|]# });\n", "mae", "g((P){ 1, #[2|]# });\n");
    // No lists: x[1], (a), [a for a in b], {**c}, f"{a}" and what is assigned to.
    check_python("#[;|]#x[1, 2]; (a); [a for a in b]; {**c}; f\"{a}\"; (d,)\n", "]e", ";x[1, 2]; (a); [a for a in b]; {**c}; f\"{a}\"; (#[d|]#,)\n");
    check_python("#[;|]#\n[a, b] = {x: 1 for x in y}\n", "]e", ";\n[a, b] = {#[x: 1|]# for x in y}\n");
}

static void parts_of_m68k(void)
{
    // Also a comment without a mark, and brackets in one don't count.
    check_m68k("#[ |]#move d0,d1  one (\n rts two\n", "]c", " move d0,d1  #[one (|]#\n rts two\n");
    check_m68k(" move d0,d1  one (\n rts two\n#[ |]#nop\n", "[c", " move d0,d1  one (\n rts #[|two]#\n nop\n");
    check_m68k(" rem\n a\n #[b|]#\n erem\n nop\n", "mic", " rem#[\n a\n b\n erem|]#\n nop\n");
    check_m68k(" move #[(|]#a0),d1  )\n", "mm", " move (a0#[)|]#,d1  )\n");
    check_m68k(" move (a#[0|]#),d1\n", "mim", " move (#[a0|]#),d1\n");
    // A backslash is nothing special in a string, and two quotes are one in it.
    check_m68k(" dc.b #[\"|]#C:\\\",0\n", "mm", " dc.b \"C:\\#[\"|]#,0\n");
    check_m68k(" dc.b 'i#[t|]#''s'\n", "mim", " dc.b '#[it''s|]#'\n");
    check_m68k(" dc.b '''#[a|]#'\n", "mim", " dc.b '#[''a|]#'\n");
    check_m68k(" dc.b #['|]#',0\n", "mm", " dc.b '#['|]#,0\n");
    // There are no functions or lists, whatever C would make of it.
    check_m68k("#[ |]#x f(a) {b,c}\n", "]f", "#[ |]#x f(a) {b,c}\n");
    check_m68k(" x f(#[a|]#) {b,c}\n", "maa", " x f(#[a|]#) {b,c}\n");
    check_m68k(" x f(a) {b,c}#[\n|]#", "[e", " x f(a) {b,c}#[\n|]#");
}

static void comments(void)
{
    check_c("// a\n\n// #[b|]#\n// c\nx;\n", "mic", "// a\n\n#[// b|]#\n// c\nx;\n");
    check_c("// a\n\n// #[b|]#\n// c\nx;\n", "mac", "#[// a\n\n// b|]#\n// c\nx;\n");
    check_c("x /* a\n#[\n|]# b */ y;\n", "mac", "x #[/* a\n\n b */|]# y;\n");
    check_c("#[x|]# \"//\" / 2; /* a */ // b\ny;\n", "]c", "x \"//\" / 2; #[/* a */ // b|]#\ny;\n");
    check_c("/* a\n b\n #[c|]# */ x;\n", "mac", "#[/* a\n b\n c */|]# x;\n");
    check_c("/* a\n b\n #[c|]# */ x;\n", "mic", "#[/* a\n b\n c */|]# x;\n");
    check_c("x; // a\n// b\n#[y|]#;\n", "[c", "x; #[|// a\n// b]#\ny;\n");
    check_c("x; #[/|]#/ a\n// b\ny; // c\n", "]c", "x; // a\n// b\ny; #[// c|]#\n");
    // Those below a block of Python are apart from those in it.
    check_python("#[d|]#ef f():\n    x  # a\n    # b\n  # c\n# d\ny\n", "]c", "def f():\n    x  #[# a\n    # b|]#\n  # c\n# d\ny\n");
    check_python("#[d|]#ef f():\n    x  # a\n    # b\n  # c\n# d\ny\n", "2]c", "def f():\n    x  # a\n    # b\n  #[# c\n# d|]#\ny\n");
}

static void going_there(void)
{
    static const char three[] = "int f() { }\n#[i|]#nt g() { }\nint h() { }\n";
    check_c(three, "]f", "int f() { }\nint g() { }\n#[int h() { }|]#\n");
    check_c(three, "[f", "#[|int f() { }]#\nint g() { }\nint h() { }\n");
    check_c("#[;|]#int f() { }\nint g() { }\nint h() { }\n", "2]f<A-.>", ";int f() { }\nint g() { }\n#[int h() { }|]#\n");
    check_c(three, "v]f", "int f() { }\n#[int g() { }\nint h() { }|]#\n");
    check_c(three, "v[f", "#[|int f() { }\n]#int g() { }\nint h() { }\n");
    check_c("struct a { int x; };\n#[;|]#\nenum b { C };\n", "]t", "struct a { int x; };\n;\n#[enum b { C }|]#;\n");
    check_c("struct a { int x; };\n#[;|]#\nenum b { C };\n", "[t", "#[|struct a { int x; }]#;\n;\nenum b { C };\n");
    check_c("f(a, g(b), #[c|]#);\n", "[a", "f(a, #[|g(b),]# c);\n");
    check_c("f(a, g(b) + #[c|]#);\n", "[a", "f(a, g(#[|b]#) + c);\n");
    check_c("f(#[a|]#, g(b), c);\n", "]a", "f(a, #[g(b),|]# c);\n");
    check_c("enum b { A, B, #[C|]# };\n", "2[e", "enum b { #[|A]#, B, C };\n");
    check_python("class A:\n    def test_a(self): pass\n    def b(self): pass\n    def test_c(self): pass\n#[x|]#\n", "2[T", "class A:\n    #[|def test_a(self): pass]#\n    def b(self): pass\n    def test_c(self): pass\nx\n");
    check_python("#[x|]#\ndef b(): pass\ndef test_c(): pass\n", "]TmiT", "x\ndef b(): pass\ndef test_c(): #[pass|]#\n");
    check_python("def f():\n    def g():\n        x\n\n#[y|]#\n", "[f", "#[|def f():\n    def g():\n        x]#\n\ny\n");
    // Nothing there: in the text, or of that kind.
    check_c("#[a|]#;\n", "]f]t]a]c]T]e[f[t[a[c[T[e", "#[a|]#;\n");
    check_c("#[|]#", "]fmaf[c", "#[|]#");
    check_keys("#[a|]#(b)\n", "]amia", "#[a|]#(b)\n");
    open_marked("#[a|]#(b)\n");
    press("]a");
    check_text(buf_string(&ed.status), "Syntax-tree is not available in current buffer");
    close_editor();
}

// Esc comes at any moment of the search.
static void stopped_halfway(void)
{
    static const char text[] = "#[;|]#\nint f(void)\n{\n  if (a) {\n    b;\n  }\n}\n";
    int stopped = 0;
    for (long after = 1; after < 40; after++) {
        open_marked(text);
        document_set_language(ed.view->doc, &language_c);
        platform_escape_after = after;
        press("]f");
        bool was_stopped = platform_escape_waits;
        platform_escape_waits = false;
        platform_escape_after = 0;
        check_text(marked_text(), was_stopped ? text : ";\n#[int f(void)\n{\n  if (a) {\n    b;\n  }\n}|]#\n");
        stopped += was_stopped;
        close_editor();
    }
    check(stopped > 3 && stopped < 39);
}

// Something odd at every place must not go outside the text, nor go on for ever.
static void anywhere_in_broken_programs(void)
{
    static const char *const texts[] = {
        "f(a, [b {c) ] // x\n } /* y", "template <int f() : {} { ( \"a", "struct { } class A : { enum , , = } ;", "x) } ] {,=:} (,) ((", "def f(:\n  [a for,\n class A\n def",
        "lambda : {a:,**} (lambda x\n#", "@\n\\\nasync def\n  x: (,)", "#define A {\\\n(b,\n[c] {d}\n",
        "f([n), 1])", "nt([)1])", "v[(i] + 1)];", "B{\n\"\"#}\n", "{a #b, (c}, d) #",
    };
    static const Language *const languages[] = {&language_c, &language_cpp, &language_python};
    static const char kinds[] = "ftacTem";
    for (unsigned i = 0; i < 3 * sizeof texts / sizeof *texts; i++) {
        const char *text = texts[i / 3];
        editor_init(40, 12);
        show_document(add_document(text, strlen(text)));
        document_set_language(ed.view->doc, languages[i % 3]);
        for (unsigned pos = 0; pos <= strlen(text); pos++)
            for (int k = 0; k < 4 * 7; k++) {
                static const char *const keys[] = {"mi", "ma", "]", "["};
                char press_these[8];
                snprintf(press_these, sizeof press_these, "%s%c", keys[k / 7], kinds[k % 7]);
                Selection at = {0};
                selection_add(&at, range_make(pos, pos));
                set_selection(&at);
                press(press_these);
                Range r = selection_primary(&ed.view->selection);
                check(range_from(r) >= 0 && range_to(r) <= text_len(current_text()));
            }
        close_editor();
    }
}

// Only a # at the start of its line begins a directive.
static void a_hash_in_a_list(void)
{
    check_c("B{\n\"\"#}#[\n|]#", "[e", "B{\n#[|\"\"#]#}\n");
    check_c("B{\n\"\"#}#[\n|]#", "[a", "B{\n\"\"#}#[\n|]#");
}

void tests(void)
{
    functions_of_c();
    functions_of_cpp();
    functions_of_python();
    classes();
    arguments();
    entries();
    comments();
    parts_of_m68k();
    going_there();
    stopped_halfway();
    anywhere_in_broken_programs();
    a_hash_in_a_list();
}
