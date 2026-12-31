// The colours of C and C++. compare_colours.py checks many more lines against
// the real Helix; these are the cases that must keep working.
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
        [SYN_CONSTANT_BUILTIN] = 'N', [SYN_BOOLEAN] = 'B', [SYN_CHARACTER] = 'h', [SYN_ESCAPE] = 'e', [SYN_NUMBER] = 'n',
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
        "int it;", // no parameter any more
        "ttt vv,");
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

// ---- After changes

static void replace(long start, long end, const char *with, long len)
{
    EditList list = {0};
    edit_add(&list, start, end, with, len);
    check(document_change(&view, &list, NULL));
    edit_free(&list);
}

static int state_of(const Document *of, long line)
{
    return text_state(&of->text, line);
}

// Whatever was changed, and however far the work had got each time, it ends as
// if the text had just been opened.
static void random_changes(const Language *language)
{
    static const char *const pieces[] = {
        "/*", "*/", "//", "\"", "\\\n", "\n", "\n", "\n", "{", "}", "(", ")", "R\"x(", ")x\"", "#define A", "#if", "int a", ";",
        "struct", "foo", " ", "'", "<", ">", ", ", "*", "::", "return", "= 3", "?", ":", "[", "]",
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
            same = memcmp(&doc.states.states[state_of(&doc, line)], &fresh.states.states[state_of(&fresh, line)], sizeof(LineState)) == 0;
        check(same);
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

static void other_languages(void)
{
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
    random_changes(&language_c);
    random_changes(&language_cpp);
    long_text();
    very_long_line();
    deep_brackets();
    no_memory();
    other_languages();
}
