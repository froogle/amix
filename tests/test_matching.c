// Brackets, surrounding, selecting objects, and moving the view.
#include <string.h>

#include "buffers.h"
#include "failing.h"
#include "splits.h"
#include "typing.h"

static void check_message(const char *before, const char *keys, const char *want, int line)
{
    open_marked(before);
    press(keys);
    check_same(buf_string(&ed.status), want, __FILE__, line);
    check_same(marked_text(), before, __FILE__, line);
    close_editor();
}
#define check_says(before, keys, want) check_message((before), (keys), (want), __LINE__)

static void brackets_in_plain_text(void)
{
    check_keys("#[(|]#a (b) c)", "mm", "(a (b) c#[)|]#");
    check_keys("(a (b) c#[)|]#", "mm", "#[(|]#a (b) c)");
    check_keys("(#[a|]#)", "mm", "(#[a|]#)");
    check_keys("#[(|]# [", "mm", "#[(|]# [");
    check_keys("a #[<|]#b>", "vmm", "a #[<b>|]#");
    check_keys("#[{|]#} #([|)#]", "mm", "{#[}|]# [#(]|)#");
}

static void brackets_in_programs(void)
{
    // From anywhere inside, to the end of the innermost pair and back.
    check_c("f(#[a|]#, b[1]);", "mm", "f(a, b[1]#[)|]#;");
    check_c("f(#[a|]#, b[1]);", "mmmm", "f#[(|]#a, b[1]);");
    // Those in strings and comments don't count.
    check_c("#[{|]# \"}\" '}' /* } */ }", "mm", "{ \"}\" '}' /* } */ #[}|]#");
    check_c("{ // }\n#[a|]# }", "mm", "{ // }\na #[}|]#");
    check_c("f(\"#[a|]#(\" \"b\");", "mm", "f(\"a(#[\"|]# \"b\");");
    check_c("f(\"a\\\"b\" \"#[c|]#\");", "mmmm", "f(\"a\\\"b\" #[\"|]#c\");");
    check_c("// #[(|]#a)\n", "mm", "// (a#[)|]#\n");
    check_c("#[{|]# '}' }", "mm", "{ '}' #[}|]#");
    check_python("(#[a|]#, # )\n b)\n", "mm", "(a, # )\n b#[)|]#\n");
    check_c("#[{|]# /*\n } \n*/ }", "mm", "{ /*\n } \n*/ #[}|]#");
    check_c("\"\\n#[b|]#\";", "mmmm", "#[\"|]#\\nb\";");
    check_c("\"a#[b|]#\\\"c\";", "mm", "\"ab\\\"c#[\"|]#;");
    check_c("f(#[a|]#,\n b)", "mm", "f(a,\n b#[)|]#");
    // From a name, to the end of its index.
    check_c("{ x = #[t|]#[i][j] + 1; }", "mm", "{ x = t[i#[]|]#[j] + 1; }");
    check_c("{ #[p|]#->t(2).u[i]; }", "mm", "{ p->t(2).u[i#[]|]#; }");
    check_c("#[c|]#har buf[80];", "mm", "#[c|]#har buf[80];");
    check_c("char #[b|]#uf[80];", "mm", "char buf[80#[]|]#;");
    check_python("(#[t|]#ab[i], 1)\n", "mm", "(tab[i#[]|]#, 1)\n");
    check_python("(#[n|]#ot [i], 1)\n", "mm", "(not [i], 1#[)|]#\n");
    // A } closes what was left open.
    check_c("{ f(a#[;|]# }", "mm", "{ f(a; #[}|]#");
    check_c("#[{|]# f(a; g[b; }", "mm", "{ f(a; g[b; #[}|]#");
    check_c("#[(|]# }", "mm", "#[(|]# }");
    check_c("{ ( } #[)|]#", "mm", "{ ( } #[)|]#");
    check_c("{ #[a|]# ) }", "mm", "{ a ) #[}|]#");
    // Only a template's < is a bracket.
    check_cpp("a #[<|]# b; c<d> e;", "mm", "a #[<|]# b; c<d> e;");
    check_cpp("std::vector#[<|]#int> v;", "mm", "std::vector<int#[>|]# v;");
    check_python("x = f\"a{#[b|]#}c\"\n", "mm", "x = f\"a{b#[}|]#c\"\n");
    check_python("f\"a{b['#[c|]#']}d\" \"e\"\n", "mm", "f\"a{b['c#['|]#]}d\" \"e\"\n");
    // Not pairs: b"", f"" and """a""".
    check_python("f\"a{b}#[\"|]# \"e\"\n", "mm", "f\"a{b}#[\"|]# \"e\"\n");
    check_python("f(b\"#[a|]#\")\n", "mm", "f(b\"a\"#[)|]#\n");
    check_python("f(\"\"\"#[a|]#\n\"\"\")\n", "mm", "f(\"\"\"a\n\"\"\"#[)|]#\n");
}

static void far_brackets(void)
{
    Buf text = {0};
    buf_add_string(&text, "{\n");
    for (int i = 0; i < 3000; i++)
        buf_add_string(&text, "    f(a[1], \"}\"); // }\n");
    buf_add_string(&text, "}\n");
    editor_init(40, 12);
    show_document(add_document(buf_string(&text), text.len));
    document_set_language(ed.view->doc, &language_c);
    press("mm");
    check(range_from(selection_primary(&ed.view->selection)) == text.len - 2);
    press("mm");
    check(range_from(selection_primary(&ed.view->selection)) == 0);
    // In plain text it gives up long before.
    document_set_language(ed.view->doc, &language_text);
    press("ggddOa<esc>ge");
    long before = range_from(selection_primary(&ed.view->selection));
    press("mm");
    check(range_from(selection_primary(&ed.view->selection)) == before);
    close_editor();
    buf_free(&text);
}

static void stopping_a_long_search(void)
{
    // Colours are only missing below the first line.
    static const char *const keys[] = {"mm", "mim", "maf", "]f", "]a", "]c"};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++) {
        open_marked("\nint f(a) { #[b|]#; } // c\nint g(d) { }\n");
        document_set_language(ed.view->doc, &language_c);
        platform_escape_waits = true;
        press(keys[i]);
        platform_escape_waits = false;
        check_text(marked_text(), "\nint f(a) { #[b|]#; } // c\nint g(d) { }\n");
        press("mm");
        check_text(marked_text(), "\nint f(a) { b; #[}|]# // c\nint g(d) { }\n");
        close_editor();
    }
}

static void surrounding(void)
{
    check_keys("#[a|]#\r\n#(b|)#", "ms<ret>", "#[\r\na\r\n|]#\r\n#(\r\nb\r\n|)#");
    check_keys("#[a|]#", "ms<tab>", "#[a|]#");
    check_keys("(#[a|]#)", "mr(<ret>", "(#[a|]#)");
    check_keys("#[ab|]# #(|c)#", "ms(", "#[(ab)|]# #(|(c))#");
    check_keys("#[ab|]#", "ms]", "#[[ab]|]#");
    check_keys("#[ab|]#", "ms\"", "#[\"ab\"|]#");
    check_keys("#[ab|]#", "ms<ret>", "#[\nab\n|]#");
    check_keys("#[ab|]#", "ms<esc>", "#[ab|]#");
    check_keys("(#[a|]#)", "md(", "#[a|]#");
    check_keys("((#[a|]#))", "2md)", "(#[a|]#)");
    check_keys("[(#[a|]#)]", "2mdm", "(#[a|]#)");
    check_keys("\"#[a|]# \" \"#(b|)#\"", "md\"", "#[a|]#  #(b|)#");
    check_keys("(#[a|]#)", "mr({", "{#[a|]#}");
    check_keys("(#[a|]#)", "mrm'", "'#[a|]#'");
    check_keys("(#[a|]#)", "mr(<esc>", "(#[a|]#)");
    check_keys("(#[a|]#)", "mr({u", "(#[a|]#)");
    check_keys("(#[a|]#) (#(b|)#)", "mr([", "[#[a|]#] [#(b|)#]");
    check_says("#[a|]#b", "md(", "Surround pair not found around all cursors");
    check_says("a#[b|]#", "md(", "Cursor range exceeds text length");
    check_says("\"a#[\"|]# ", "md\"", "Cursor on ambiguous surround pair");
    check_says("(#[a|]#b#(c|)#)", "md(", "Cursors overlap for a single surround pair range");
}

static void replacing_shows_the_pair(void)
{
    open_marked("(#[a|]#)");
    press("mr(");
    check_text(marked_text(), "#[(|]#a#()|)#");
    press("<esc>");
    check_text(marked_text(), "(#[a|]#)");
    close_editor();
}

static void words_and_pairs_as_objects(void)
{
    check_keys("ab #[c|]#d. e", "miw", "ab #[cd|]#. e");
    check_keys("ab #[c|]#d  e", "maw", "ab #[cd  |]#e");
    check_keys("ab  c#[d|]#", "maw", "ab#[  cd|]#");
    check_keys("ab #[c|]#d. e", "miW", "ab #[cd.|]# e");
    check_keys("ab. #[ |]#e", "miw", "ab. #[ |]#e");
    check_keys("ab.#[ |]#e", "miW", "#[ab.|]# e");
    check_keys("(a #[b|]# c)", "mi(", "(#[a b c|]#)");
    check_keys("(a #[|b]# c)", "ma)", "#[|(a b c)]#");
    check_keys("[(#[a|]#)]", "2mam", "#[[(a)]|]#");
    check_keys("[(#[a|]#)]", "mammam", "#[[(a)]|]#");
    check_keys("[(#[a|]#)]", "mamma3", "[#[(a)|]#]");
    check_keys("\"a #[b|]#\" ", "mi\"", "\"#[a b|]#\" ");
    check_keys("#[a|]# b", "mi(", "#[a|]# b");
    check_keys("([#[a|]#)]", "mim", "(#[[a|]#)]");
    check_keys("[(#[a) b|]#]", "mim", "[#[(a) b|]#]");
    check_c("f((#[a|]#))", "mammam", "f#[((a))|]#");
    check_c("f(#[a|]#, \"b)\") ;", "mim", "f(#[a, \"b)\"|]#) ;");
    // Several at once, with nothing left in them.
    check_keys("(#[a|]#) (#(b|)#)", "mi(d", "(#[)|]# (#()|)#");
}

static void paragraphs(void)
{
    check_keys("#[a|]#\nb\n\n\nc\n", "]p", "#[a\nb\n\n\n|]#c\n");
    check_keys("#[a|]#\nb\n\n\nc\nd\n\ne\n", "2]p", "#[a\nb\n\n\nc\nd\n\n|]#e\n");
    check_keys("#[a|]#\nb\n\n\nc\nd\n\ne\n", "]p<A-.>", "a\nb\n\n\n#[c\nd\n\n|]#e\n");
    check_keys("#[a|]#\nb\n\n\nc\nd\n\ne\n", "v]p]p", "#[a\nb\n\n\nc\nd\n\n|]#e\n");
    check_keys("a\nb\n\n\nc\n#[d|]#\n", "[p", "a\nb\n\n\n#[|c\nd]#\n");
    check_keys("a\n\nb#[c|]#\n", "[p", "a\n\n#[|bc]#\n");
    check_keys("a\n\n#[b|]#\n", "[p", "#[|a\n\n]#b\n");
    check_keys("a\n\n#[b|]#\n", "2mip", "#[a\n\nb\n|]#");
    check_keys("a\n#[b|]#\n\n\nc\nd\n", "mip", "#[a\nb\n|]#\n\nc\nd\n");
    check_keys("a\n#[b|]#\n\n\nc\nd\n", "map", "#[a\nb\n\n\n|]#c\nd\n");
    check_keys("a\nb\n#[\n|]#c\nd\n", "mip", "a\nb\n\n#[c\nd\n|]#");
    check_keys("#[a|]#\n\nb\n\nc\n", "2map", "#[a\n\nb\n\n|]#c\n");
}

static void empty_lines(void)
{
    check_keys("a\n#[b|]#\nc", "] ", "a\n#[b|]#\n\nc");
    check_keys("a\n#[b|]#\nc", "2[ ", "a\n\n\n#[b|]#\nc");
    check_keys("#[a|]#", "] ", "#[a|]#\n");
    check_keys("#[a\nb|]#\nc", "] ", "#[a\nb|]#\n\nc");
    check_keys("#[a\nb|]#\nc", "[ ", "\n#[a\nb|]#\nc");
    check_keys("#[a|]#\r\nb", "] ", "#[a|]#\r\n\r\nb");
}

static void the_last_change(void)
{
    check_keys("a\n#[b|]#\nc", "ixy<esc>ggg.", "a\nxy#[b|]#\nc");
    check_keys("a\n#[b|]#\nc", "gg.g.", "#[a|]#\nb\nc");
    // Of several, the one at the primary cursor.
    check_keys("#[a|]# b\n#(a|)# d\n", "cxx<esc>,jg.", "xx#[ |]#b\nxx d\n");
    check_keys("a\n#[b|]#\nc", "ixyz<esc>uggg.", "#[a|]#\nb\nc");
    check_keys("a\n#[b|]#\nc", "ixyz<esc>gjix<esc>uggg.", "a\nxyz#[b|]#\nc");
}

static void what_keeps_select_mode(void)
{
    static const char *const keep[] = {"J", "<C-a>", "x", "mm", "mi(", "] "}, *const leave[] = {"~", ">", "y", "gn", "ms("};
    for (unsigned i = 0; i < sizeof keep / sizeof *keep; i++) {
        open_marked("(a #[1|]#)\nb\n");
        press("v");
        press(keep[i]);
        check(ed.mode == MODE_SELECT);
        close_editor();
    }
    for (unsigned i = 0; i < sizeof leave / sizeof *leave; i++) {
        open_marked("(a #[1|]#)\nb\n");
        press("v");
        press(leave[i]);
        check(ed.mode == MODE_NORMAL);
        close_editor();
    }
    check_keys("#[a|]#\nb\nc", "v2G", "a\n#[b|]#\nc");
    check_keys("#[a|]#\nb\nc", "vge", "#[a\nb\nc|]#");
    check_keys("a\nb\n#[c|]#", "vgg", "#[|a\nb\nc]#");
    check_keys("#[a|]#\nb\nc", "jixy<esc>ggvg.", "#[a\nxyb|]#\nc");
    check_keys("a\nb\n#[c|]#", "vgt", "#[|a\nb\nc]#");
    check_keys("#[a|]#b\n", "vZ<esc>l", "a#[b|]#\n");
    check_keys("#[a|]#\nb\nc", "v2gg", "#[a\nb|]#\nc");
}

static long top_line(void)
{
    return text_line_of(current_text(), ed.view->top);
}

static void moving_the_view(void)
{
    Buf text = {0};
    for (int i = 0; i < 100; i++)
        buf_printf(&text, "%d 456789 123456789 123456789 123456789 123456789 123456789\n", i % 10);
    editor_init(40, 12);
    show_document(add_document(buf_string(&text), text.len));
    ed.settings.scrolloff = 2;
    press("50Gzz");
    check(top_line() == 49 - 5);
    press("zt");
    check(top_line() == 49 - 2);
    press("zb");
    check(top_line() == 49 - 9 + 2);
    press("zz3zj");
    check(top_line() == 49 - 5 + 3);
    press("zk");
    check(top_line() == 49 - 5 + 2);
    // Z stays open until Esc, and other keys do nothing in it.
    press("Zjjx3j");
    check(top_line() == 49 - 5 + 7);
    long top = top_line();
    press("<esc>j");
    check(top_line() == top && ed.view->selection.count == 1);
    press("30lzm");
    check(ed.view->left == 30 - (40 - gutter_width(ed.view)) / 2);
    press("0ghzm");
    check(ed.view->left == 0);
    close_editor();
    buf_free(&text);
}

static void no_memory(void)
{
    static const char *const keys[] = {"ms(", "mr([", "md(", "] "};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        for (long nth = 1;; nth++) {
            open_marked("[(#[a|]#) (#(b|)#)]");
            mem_fail_at = nth;
            press(keys[i]);
            bool failed = mem_fail_at == 0;
            mem_fail_at = 0;
            check(ed.view->selection.count == 2);
            check(!failed || ed.status_is_error || document_is_modified(ed.view->doc));
            close_editor();
            if (!failed)
                break;
        }
}

void tests(void)
{
    brackets_in_plain_text();
    brackets_in_programs();
    far_brackets();
    stopping_a_long_search();
    surrounding();
    replacing_shows_the_pair();
    words_and_pairs_as_objects();
    paragraphs();
    empty_lines();
    the_last_change();
    what_keeps_select_mode();
    moving_the_view();
    no_memory();
}
