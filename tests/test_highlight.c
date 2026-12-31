// The colours of C, C++, Python and 680x0 assembly. For all but the last,
// compare_colours.py checks many more lines against the real Helix; these are the
// cases that must keep working.
#include <stdlib.h>
#include <string.h>

#include "buffers.h"
#include "editor.h"
#include "harness.h"
#include "highlight.h"
#include "theme.h"

static Document doc;
static View view;

static void open_text(const char *text, long len, const Language *language)
{
    memset(&view, 0, sizeof view);
    check(document_init(&doc, text, len));
    check(view_attach(&view, &doc));
    document_set_language(&doc, language);
}

static void close_text(void)
{
    view_detach(&view);
    document_free(&doc);
}

static void finish_colours(void)
{
    while (!highlight_is_done(&doc))
        highlight_work(&doc, 1000);
}

// One letter for each style, so that a line of them fits under the text.
static char letter_for(StyleName style)
{
    static const char letters[STYLE_COUNT] = {
        [UI_TEXT] = ' ', [UI_ERROR] = '!', [SYN_ATTRIBUTE] = 'a', [SYN_COMMENT] = 'c', [SYN_CONSTANT] = 'C',
        [SYN_CONSTANT_BUILTIN] = 'N', [SYN_BOOLEAN] = 'B', [SYN_CHARACTER] = 'h', [SYN_ESCAPE] = 'e', [SYN_NUMBER] = 'n', [SYN_INTEGER] = 'n', [SYN_FLOAT] = 'D',
        [SYN_FUNCTION_BUILTIN] = 'b', [SYN_METHOD] = 'y', [SYN_IMPORT] = 'I', [SYN_KEYWORD_FUNCTION] = 'd', [SYN_PUNCTUATION_SPECIAL] = '{',
        [SYN_CONSTRUCTOR] = 'K', [SYN_FUNCTION] = 'f', [SYN_FUNCTION_SPECIAL] = 'F', [SYN_KEYWORD] = 'k',
        [SYN_CONTROL] = 'g', [SYN_CONDITIONAL] = 'i', [SYN_EXCEPTION] = 'x', [SYN_REPEAT] = 'l', [SYN_RETURN] = 'r',
        [SYN_DIRECTIVE] = '#', [SYN_KEYWORD_OPERATOR] = 'o', [SYN_STORAGE_MODIFIER] = 's', [SYN_STORAGE_TYPE] = 'S',
        [SYN_LABEL] = 'L', [SYN_NAMESPACE] = 'M', [SYN_OPERATOR] = '=', [SYN_PUNCTUATION] = '.', [SYN_BRACKET] = '(',
        [SYN_DELIMITER] = ',', [SYN_STRING] = '"', [SYN_TYPE] = 'T', [SYN_TYPE_BUILTIN] = 't', [SYN_VARIANT] = 'E',
        [SYN_VARIABLE] = 'v', [SYN_VARIABLE_BUILTIN] = 'V', [SYN_MEMBER] = 'm', [SYN_PARAMETER] = 'p', [SYN_URL] = 'u',
        [SYN_TAG] = '@', [SYN_HINT] = '1', [SYN_INFO] = '2', [SYN_WARNING] = '3',
    };
    return letters[style];
}

// `lines` alternates text and the styles wanted under it.
static void check_colours(const Language *language, const char *const *lines, int count, int at_line)
{
    Buf text = {0};
    for (int i = 0; i < count; i += 2) {
        buf_add_string(&text, lines[i]);
        buf_add_char(&text, '\n');
    }
    open_text(text.data, text.len, language);
    finish_colours();
    for (int i = 0; i < count; i += 2) {
        static char got[200];
        const unsigned char *styles = highlight_line(&doc, i / 2);
        int len = strlen(lines[i]);
        check(styles != NULL);
        for (int at = 0; at < len; at++)
            got[at] = lines[i][at] == ' ' ? ' ' : letter_for(styles[at]);
        while (len > 0 && got[len - 1] == ' ')
            len--;
        got[len] = '\0';
        check_same(got, lines[i + 1], __FILE__, at_line + i / 2);
    }
    close_text();
    buf_free(&text);
}
#define check_lines(language, ...) \
    check_colours(&(language), (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *), __LINE__)

static void c_statements(void)
{
    check_lines(language_c,
        "static const char *name(struct item *it, Foo b)",
        "ssssss sssss tttt tffff(SSSSSS TTTT tpp, TTT p(",
        "{",
        "(",
        "    Foo *p = &it->next[3], q = {.a = 'x'};",
        "    TTT tv = =pp,,mmmm(n(, v = (,m = hhh(,",
        "    if (!b) return NULL; else goto out;",
        "    ii (=p( rrrrrr CCCC, iiii gggg LLL,",
        "    for (int i = 0; i < MAX; i++) it->run(i, -1);",
        "    lll (ttt v = n, v = CCC, v==( pp,,fff(v, nn(,",
        "out:",
        "LLL,",
        "    return (Foo *)x + sizeof(int) * 0x1fUL;",
        "    rrrrrr (TTT t(v = kkkkkk(ttt( = nnnnnn,",
        "}",
        "(",
        "int it; i++-1; i = -1;", // no parameter any more
        "ttt vv, v===n, v = nn,");
    check_lines(language_c,
        "typedef struct { int a, *b; void (*f)(int); } Bar;",
        "SSSSSSS SSSSSS ( ttt m, tm, tttt (tm((ttt(, ( TTT,",
        "enum colour { RED, blue = RED | 4 };",
        "SSSS TTTTTT ( EEE, EEEE = CCC = n (,",
        "x = a ? b : c; switch (x) { case A: default: break; }",
        "v = v = v = v, iiiiii (v( ( iiii C, iiiiiii, ggggg, (");
}

static void cpp_statements(void)
{
    check_lines(language_cpp,
        "template <typename T> class Foo : public ns::Base<T> {",
        "SSSSSSSS (SSSSSSSS T( SSSSS TTT , kkkkkk MM,,TTTT(T( (",
        "public:",
        "kkkkkk,",
        "    Foo(int a, const T &b) : a_(a) {}",
        "    KKK(ttt p, sssss T tp( , mm(v( ((",
        "    ~Foo() override; bool operator==(const Foo &o);",
        "    KKKK(( kkkkkkkk, tttt kkkkkkkk==(sssss TTT tp(,",
        "    std::vector<int> items_;",
        "    MMM,,TTTTTT(ttt( mmmmmm,",
        "};",
        "(,",
        "void Foo::run() { auto f = [this](int a) { return a < 3 && a > 1; }; }",
        "tttt MMM,,fff(( ( TTTT v = (VVVV((ttt p( ( rrrrrr v = n == v = n, (, (",
        "using namespace std; auto p = new Foo(1); throw static_cast<int>(x);",
        "kkkkk SSSSSSSSS MMM, TTTT v = kkk TTT(n(, xxxxx kkkkkkkkkkk(ttt((v(,");
}

static void preprocessor_lines(void)
{
    check_lines(language_c,
        "#include <stdio.h> // a",
        "######## \"\"\"\"\"\"\"\"\" cc c",
        "  # define TWICE(x) \\",
        "  # ###### FFFFF(v(",
        "    if (x) /* b */ \\",
        "",
        "    return",
        "",
        "#define ONE 1 /* it goes",
        "####### CCC   cc cc cccc",
        "   on */",
        "   cc cc",
        "#if defined(A) && B > 3",
        "### #######(C( == C = n",
        "#endif /* c */",
        "###### cc c cc",
        "int x;",
        "ttt v,");
}

static void strings_and_comments(void)
{
    check_lines(language_c,
        "/* TODO: x FIXME http://a.b/c. #12 @me",
        "cc 2222c c !!!!! uuuuuuuuuuuuc nnn @@@",
        "NOTE(pete): y foo-HACK */ int",
        "2222cCCCCcc c cccc3333 cc ttt",
        "// goes on \\",
        "cc cccc cc c",
        "here",
        "cccc",
        "s = \"a\\n\\x41%d\" \"never closed",
        "v = \"\"eeeeee\"\"\" \"\"\"\"\"\" \"\"\"\"\"\"",
        "int x; s = \"goes \\",
        "ttt v, v = \"\"\"\"\" \"",
        "on\"; '\\0'",
        "\"\"\", heeh");
    check_lines(language_cpp,
        "auto s = R\"ab(x )\" \\n",
        "TTTT v = \"\"\"\"(\" \"\" \"\"",
        "  // no )ab\"; int",
        "  \"\" \"\" (\"\"\", ttt");
}

static void python_statements(void)
{
    check_lines(language_python,
        "import os.path, sys as system",
        "IIIIII MM,vvvv, MMM gg MMMMMM",
        "from .foo import (Bar as Baz, MAX_X,",
        "gggg ,MMM IIIIII (TTT gg TTT, CCCCC,",
        "    qux)",
        "    MMM(",
        "@foo.bar(x)",
        "fvvv,yyy(v(",
        "class Foo(Base, metaclass=Meta):",
        "kkkkk TTT(TTTT, vvvvvvvvv=TTTT(,",
        "    x: Dict[str, foo.bar] = None",
        "    v, TTTT(ttt, TTT,TTT( = NNNN",
        "    async def g(self): await self.x()",
        "    kkkkk ddd f(VVVV(, ggggg VVVV,y((");
}

static void python_names(void)
{
    check_lines(language_python,
        "import json",
        "IIIIII MMMM",
        "def f(self, a, *args, b: int = 3) -> foo:",
        "ddd f(VVVV, p, =pppp, p, ttt = n( == TTT,",
        "    return a + b[args] + json.a(lambda q: q + a, q)",
        "    rrrrrr p = p(pppp( = MMMM,p(dddddd p, p = p, v(",
        "",
        "",
        "    # a and b",
        "    c c ccc c",
        "    c = a",
        "    v = p",
        "a = b",
        "v = v",
        "def __init__(self): super().run(Foo(1), len(json))",
        "ddd KKKKKKKK(VVVV(, bbbbb((,yyy(KKK(n(, bbb(MMMM((");
}

static void python_words_that_are_names(void)
{
    check_lines(language_python,
        "match x:",
        "iiiii v,",
        "    case Foo(a=1, b=c) | _ if x is not None:",
        "    iiii TTT(v=n, v=M( =   ii v oo ooo NNNN,",
        "        pass",
        "        gggg",
        "match = case.type(print)",
        "vvvvv = vvvv,yyyy(vvvvv(",
        "print a; print(a)",
        "kkkkk v, bbbbb(v(",
        "for i in [j for j in a if j in b]: yield from c",
        "lll v ll (v lll v ll v ii v oo v(, rrrrr rrrr v",
        "raise ValueError from e",
        "xxxxx tttttttttt xxxx v");
}

static void python_strings(void)
{
    check_lines(language_python,
        "a = f\"b {c!r:>{d}} {{e}}\\n\" rb'\\n' '\\q'",
        "v = \"\"\" {v\"\",\"(v({ \"\"\"\"\"ee\" \"\"\"\"\"\" \"\"\"\"",
        "a = f\"\"\"{",
        "v = \"\"\"\"{",
        "    foo(a, 'x')} \\x41",
        "    fff(v, \"\"\"({ eeee",
        "\"\"\"; b = 'goes \\",
        "\"\"\", v = \"\"\"\"\" e",
        "on'; 1.5e3 + 0x1F",
        "\"\"\", DDDDD = nnnn");
}

// What is still being typed doesn't spoil the lines below it.
static void python_unfinished(void)
{
    check_lines(language_python,
        "c = 'never + 1",
        "v =  vvvvv = n",
        "def f(a:",
        "ddd f(p,",
        "def g(b): pass",
        "ddd f(p(, gggg");
    check_lines(language_python,
        "x = f\"{a\"",
        "v = \"\"{v",
        "y: foo = 1", // could still belong to the { }
        "v, \"\"\" \" \"",
        "z = b",
        "v = v");
}

static void python_very_long_line(void)
{
    char code[2100];
    memset(code, 'x', sizeof code);
    memcpy(code, "a = ('", 6);
    memcpy(code + 2080, "')\nx: b", 7);
    open_text(code, 2087, &language_python);
    finish_colours();
    check(highlight_line(&doc, 0) == NULL);
    check(highlight_line(&doc, 1)[3] == SYN_TYPE); // not so inside a bracket
    close_text();
}

// Helix doesn't know 680x0 assembly. What is a label or a comment here is so to vasm.
static void m68k_lines(void)
{
    check_lines(language_m68k,
        "* TODO: all",
        "c 2222c ccc",
        "start:  MOVE.L  #$fF,D0     ; it's all",
        "LLLLL,  ffffTT  =nnn,NN     c cccc ccc",
        "        movem.l d0-d7/a0-A6,-(sp)  saved",
        "        fffffTT NN=NN=NN=NN,=(NN(  ccccc",
        "        lea     table(pc,d1.w*4),a0",
        "        fff     vvvvv(NN,NNTT=n(,NN",
        "        dbra    d0, .loop",
        "        gggg    NN, LLLLL",
        "        fbngt.x a, b, c",
        "        gggggTT v, v, v",
        "        rts     to who called",
        "        rrr     cc ccc cccccc",
        "        ; alone",
        "        c ccccc",
        "        * alone",
        "        c ccccc",
        "        jsr     _LVOOpen(a6) * opens",
        "        ggg     vvvvvvvv(NN( c ccccc",
        "        trapgt.w #2",
        "        gggggg" "TT =n",
        "end     bra.s   *+4;x",
        "LLL     gggTT   ==ncc");
}

static void m68k_names(void)
{
    check_lines(language_m68k,
        ".loop\\@  subq.b #1,MAX(a0)",
        "LLLLLpp  ffffTT =n,CCC(NN(",
        "1$      beq.w  1$",
        "LL      gggTT  LL",
        "  here:: nop",
        "  LLLL,, fff",
        "SIZE    equ    12 bytes",
        "CCCC    ###    nn ccccc",
        "size=OLD+1 more",
        "CCCC=CCC=n cccc",
        "size    equ    (OLD + 1)", // vasm stops there too, with a warning
        "CCCC    ###    (CCC c cc",
        "field   rs.w   1",
        "CCCCC   ##TT   n",
        "copy    macro  from,to",
        "FFFF    #####  ccccccc",
        "        macro  copy",
        "        #####  FFFF",
        "        move.\\0 \\1,x\\2 \\3",
        "        ffffTTT pp,vpp cc",
        "        b\\1.s  d8",
        "        FppTT  vv",
        "        endm",
        "        ####",
        "        copy   a,b",
        "        FFFF   v,v",
        "        bsr    main.loop",
        "        ggg    vvvvLLLLL",
        "        move.w main.w,main.word",
        "        ffffTT vvvvTT,vvvvLLLLL");
}

static void m68k_directives(void)
{
    check_lines(language_m68k,
        "        ifnd   A_I",
        "        iiii   CCC",
        "        include exec/types.i  all",
        "        IIIIIII \"\"\"\"\"\"\"\"\"\"\"\"  ccc",
        "        incbin \"a b\",4",
        "        IIIIII \"\" \"\",n",
        "        else   not",
        "        iiii   ccc",
        "        elseif not",
        "        iiiiii ccc",
        "        rept   4",
        "        llll   n",
        "        endc",
        "        iiii",
        "        section text,code",
        "        ####### vvvv,vvvv",
        "        dc.b   'it''s \\1;',\"C:\\\",0",
        "        ##TT   \"\"\"\"\"\" ee\"\",\"\"\"\"\",n",
        "        dc.l   @17,%101,1.5e3,'never; x",
        "        ##TT   nnn,nnnn,nnnnn,\"\"\"\"\"\"\" \"",
        "        print  <a b>,a<b",
        "        FFFFF  \"\" \"\",v=v");
}

static void m68k_rem(void)
{
    check_lines(language_m68k,
        "        REM    it goes on",
        "        ###    cc cccc cc",
        "  nop",
        "  ccc",
        "erem    nop",
        "cccc    ccc",
        "        rem",
        "        ###",
        "x: erem",
        "cc cccc",
        "  nop",
        "  fff",
        "rem     nop", // only a label
        "LLL     fff",
        "  nop",
        "  fff");
}

// ---- After changes

static void replace(long start, long end, const char *with, long len)
{
    EditList list = {0};
    edit_add(&list, start, end, with, len);
    check(document_change(&view, &list, NULL));
    edit_free(&list);
}

static LineState state_of(const Document *of, long line)
{
    int number = text_state(&of->text, line);
    return number == 0 ? (LineState){0} : of->states.states[number];
}

// Whether each line looks as it does when it is worked out from the text.
static bool looks_right(void)
{
    for (long line = 0; line < text_line_count(&doc.text); line++) {
        static char text[MOST_OF_A_LINE];
        static unsigned char wanted[MOST_OF_A_LINE];
        long start = text_line_start(&doc.text, line), len = text_line_end(&doc.text, line) - start;
        LineState state = state_of(&doc, line);
        text_copy(&doc.text, start, len, text);
        doc.language->highlight(&state, text, len, wanted);
        if (len > 0 && memcmp(highlight_line(&doc, line), wanted, len) != 0)
            return false;
    }
    return true;
}

// Whatever was changed, and however far the work had got each time, it ends as
// if the text had just been opened.
static void random_changes(const Language *language)
{
    static const char *const pieces[] = {
        "/*", "*/", "//", "\"", "\\\n", "\n", "\n", "\n", "{", "}", "(", ")", "R\"x(", ")x\"", "#define A", "#if", "int a", ";",
        "struct", "foo", " ", "'", "<", ">", ", ", "*", "::", "return", "= 3", "?", ":", "[", "]",
        "'''", "f\"{", "}\"", "def f(a):\n", "    ", "lambda b:", "import a", "#", "\n rem\n", "erem\n",
    };
    open_text("", 0, language);
    for (int round = 0; round < 1500; round++) {
        long len = text_len(&doc.text), start = pick(len + 1), end = start + pick(5);
        if (end > len || pick(3))
            end = start;
        if (len > 1500)
            end = len; // begin again
        if (pick(12) == 0) {
            document_undo(&view);
        } else {
            const char *piece = pieces[pick(sizeof pieces / sizeof *pieces)];
            replace(start, end, piece, strlen(piece));
        }
        document_commit(&view);
        highlight_work(&doc, pick(100));
        if (pick(10))
            continue;
        finish_colours();
        Document fresh;
        char *copy = malloc(text_len(&doc.text) + 1);
        text_copy(&doc.text, 0, text_len(&doc.text), copy);
        document_init(&fresh, copy, text_len(&doc.text));
        document_set_language(&fresh, language);
        highlight_work(&fresh, 1000000);
        bool same = highlight_is_done(&fresh);
        for (long line = 1; line < text_line_count(&doc.text) && same; line++)
            same = memcmp(&(LineState[]){state_of(&doc, line)}, &(LineState[]){state_of(&fresh, line)}, sizeof(LineState)) == 0;
        check(same && doc.text.stale_count == 0);
        check(looks_right());
        document_free(&fresh);
        free(copy);
    }
    close_text();
}

#define MANY 20000

static void long_text(void)
{
    static const char line[] = "int x = 3; /* a */\n";
    int len = sizeof line - 1;
    char *text = malloc((long)MANY * len);
    for (long i = 0; i < MANY; i++)
        memcpy(text + i * len, line, len);
    open_text(text, (long)MANY * len, &language_c);
    free(text);
    highlight_work(&doc, 1000);
    check(!highlight_is_done(&doc) && text_first_stale(&doc.text) < 100);
    finish_colours();

    // A small change is done with a line or two.
    replace(5 * len, 5 * len, "x", 1);
    highlight_work(&doc, 1);
    check(highlight_is_done(&doc));
    // This one changes every line, a few at a time.
    replace(0, 0, "{", 1);
    highlight_work(&doc, 1000);
    check(!highlight_is_done(&doc) && text_first_stale(&doc.text) < 100);
    // Undone halfway, only what was reached is done again.
    document_commit(&view);
    document_undo(&view);
    highlight_work(&doc, 5000);
    check(highlight_is_done(&doc));
    close_text();
}

static void very_long_line(void)
{
    char *text = malloc(600000);
    memset(text, 'x', 600000);
    memcpy(text, "\"a\" /* ", 7);
    memcpy(text + 599990, "\nint a; */", 10);
    open_text(text, 600000, &language_c);
    free(text);
    highlight_work(&doc, 3000);
    check(highlight_is_done(&doc));
    check(highlight_line(&doc, 0) == NULL);
    check(highlight_line(&doc, 1)[0] == SYN_COMMENT);
    close_text();
}

static void deep_brackets(void)
{
    char text[700];
    memset(text, '(', 300);
    memset(text + 300, ')', 300);
    memcpy(text + 600, ";\nint a;", 9);
    open_text(text, 608, &language_c);
    finish_colours();
    check(highlight_line(&doc, 1)[0] == SYN_TYPE_BUILTIN);
    close_text();
}

static void no_memory(void)
{
    static const char text[] = "/*\n*/ int f(int a)\n{\n}\nint b;\n";
    for (long n = 1; n < 6; n++) {
        open_text(text, sizeof text - 1, &language_c);
        mem_fail_at = n;
        finish_colours();
        bool failed = mem_fail_at == 0;
        mem_fail_at = 0;
        check(failed == (highlight_line(&doc, 4) == NULL));
        close_text();
    }
}

// Each key in a parameter's name changes what every line of the function has to
// remember. What isn't needed any more must not pile up.
static void typing_a_parameter(void)
{
    Buf text = {0};
    buf_add_string(&text, "int f(int a)\n{\n");
    for (int i = 0; i < 50; i++)
        buf_printf(&text, "%*s(a,\n", i % 20, "");
    for (int i = 0; i < 20; i++)
        buf_add_string(&text, "{\n");
    open_text(text.data, text.len, &language_c);
    buf_free(&text);
    for (int i = 0; i < 2000; i++) {
        replace(11, 11, i % 2 ? "b" : "c", 1);
        if (i % 20 == 19)
            replace(11, 31, "", 0);
        finish_colours();
    }
    check(doc.states.count <= 512 && doc.states.cap <= 512);
    check(looks_right());

    // It goes on without memory as long as what is left behind makes room.
    for (int i = 0; i < 100; i++) {
        replace(11, 11, "d", 1);
        mem_fail_at = 1;
        finish_colours();
        mem_fail_at = 0;
    }
    check(!doc.states.failed && looks_right());
    close_text();
}

static void other_languages(void)
{
    // The same text again, in another language.
    open_text("class a;", 8, &language_c);
    check(looks_right());
    document_set_language(&doc, &language_cpp);
    check(looks_right());
    close_text();

    open_text("int a; /*\nb", 11, &language_c);
    finish_colours();
    check(highlight_line(&doc, 1)[0] == SYN_COMMENT);
    document_set_language(&doc, &language_text);
    check(highlight_is_done(&doc) && highlight_line(&doc, 1) == NULL);
    document_set_language(&doc, &language_c);
    check(!highlight_is_done(&doc) && highlight_line(&doc, 1) == NULL);
    close_text();
}

void tests(void)
{
    c_statements();
    cpp_statements();
    preprocessor_lines();
    strings_and_comments();
    python_statements();
    python_names();
    python_words_that_are_names();
    python_strings();
    python_unfinished();
    python_very_long_line();
    m68k_lines();
    m68k_names();
    m68k_directives();
    m68k_rem();
    random_changes(&language_c);
    random_changes(&language_cpp);
    random_changes(&language_python);
    random_changes(&language_m68k);
    long_text();
    very_long_line();
    deep_brackets();
    no_memory();
    typing_a_parameter();
    other_languages();
}
