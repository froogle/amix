// Changing text.
#include "typing.h"

static void typing_text(void)
{
    check_keys("#[o|]#ne", "ihi <esc>", "hi #[|o]#ne");
    check_keys("#[on|]#e", "ax<esc>", "#[onx|]#e");
    check_keys("#[one|]#", "ax<esc>", "#[onex|]#\n");
    check_keys("  o#[n|]#e", "Ix<esc>", "  x#[o|]#ne");
    check_keys("o#[n|]#e\n", "Ax<esc>", "onex#[\n|]#");
    check_keys("#[|]#", "ihi<esc>", "hi#[|]#");
    check_keys("#(a|)#b#[c|]#", "ix<esc>", "x#(|a)#bx#[|c]#");
}

static void pairs(void)
{
    check_keys("#[\n|]#", "i(a)b<esc>", "(a)b#[\n|]#");
    check_keys("#[a|]#\n", "i(<esc>", "(#[|a]#\n");
    check_keys("a#[\n|]#", "i'<esc>", "a'#[|\n]#");
    check_keys("#[\n|]#", "i[<backspace>x<esc>", "x#[\n|]#");
    check_keys("#(a|)# #[b|]#\n", "a(<esc>", "#(a(|)#) #[b(|]#)\n");
}

static void indenting(void)
{
    check_keys("    if {#[\n|]#", "i<ret>x<esc>", "    if {\n    x#[|\n]#");
    check_keys("  #[a|]#", "i<ret><esc>", "\n  #[|a]#");
    check_keys("a\n#[|]#", "ox<esc>", "a\nx#[\n|]#");
    check_keys("  f#[\n|]#", "i {<ret>x<esc>", "  f {\n      x#[|\n]#  }\n");
    check_keys("  a#[b|]#\n", "ox<esc>", "  ab\n  x#[\n|]#");
    check_keys("  a#[b|]#\n", "Ox<esc>", "  x#[\n|]#  ab\n");
    check_keys("  a#[b|]#\n", "o<esc>", "  ab\n#[\n|]#");
    check_keys("  a#[b|]#", "o<esc>", "  ab\n  #[|]#");
    check_keys("a#[b|]#\n", "2ox<esc>", "ab\nx#[\n|]#x#(\n|)#");
    check_keys("a\r\n#[b|]#\r\n", "ox<esc>", "a\r\nb\r\nx#[\r\n|]#");
    check_keys("#[a|]#", "i<tab><esc>", "    #[|a]#");
    check_keys("        #[a|]#", "i<backspace><esc>", "    #[|a]#");
    check_keys("a\n\n  #[b|]#\n", ">", "a\n\n      #[b|]#\n");
    check_keys("      #[b|]#\n", "<lt><lt>", "#[b|]#\n");
}

static void deleting_while_typing(void)
{
    check_keys("one two#[\n|]#", "i<C-w>x<esc>", "one x#[|\n]#");
    check_keys("  one#[\n|]#", "i<C-u><esc>", "  #[|\n]#");
    check_keys("a\n#[b|]#", "i<C-u><esc>", "a#[|b]#");
    check_keys("a#[b|]#c\nd", "i<C-k><C-k><esc>", "a#[d|]#");
    check_keys("#[a|]#\r\nb", "a<del><esc>", "#[a|]#b");
}

static void deleting_and_pasting(void)
{
    check_keys("#[one |]#two", "d", "#[t|]#wo");
    check_keys("#[one |]#two", "dp", "t#[one |]#wo");
    check_keys("#[one |]#two", "dP", "#[one |]#two");
    check_keys("#[a|]#\nb\n", "xdp", "b\n#[a\n|]#");
    check_keys("#[a|]#\nb", "yjp", "a\nb#[a|]#");
    check_keys("#(a|)#-#[b|]#", "yp", "a#(a|)#-b#[b|]#");
    check_keys("#[ab|]#c", "y3p", "ab#[ababab|]#c");
    check_keys("#[ab|]#c", "%d", "#[|]#");
    check_keys("#[a|]#bc", "\"zylp\"zp", "ab#[a|]#c");
    check_keys("#[a|]#bc", "yl<A-d>R", "a#[a|]#");
    check_keys("#[one|]# two", "cx<esc>", "x#[ |]#two");
    check_keys("  #[a|]#\nb\n", "xcy<esc>", "y#[\n|]#b\n");
    check_keys("#(a|)# #[b|]#", "<A-)>", "#[b|]# #(a|)#");
}

static void rewriting(void)
{
    check_keys("#[ab\r\nc|]#d", "rx", "#[xxxx|]#d");
    check_keys("#[aB\xe9|]#", "~", "#[Ab\xc9|]#");
    check_keys("#[aB|]#", "`", "#[ab|]#");
    check_keys("#[aB|]#", "<A-`>", "#[AB|]#");
    check_keys("a #[9|]#", "<C-a>", "a #[10|]#");
    check_keys("#[-1|]#", "3<C-a>", "#[2|]#");
    check_keys("#[0x0fF|]#", "<C-a>", "#[0x100|]#");
    check_keys("#[007|]#", "<C-x>", "#[006|]#");
    check_keys("#[a1|]#", "<C-a>", "#[a1|]#");
    check_keys("#[a|]#\n   b\n", "J", "#[a|]# b\n");
    check_keys("#[a\n\n  b|]#\n", "<A-J>", "a#[ |]#b\n");
    check_keys("#[a\n|]##(b|)#cd", "&", "#[a\n|]##(b|)#cd");
    check_keys("a #[=|]# 1\nbcd #(=|)# 2", "&", "a   #[=|]# 1\nbcd #(=|)# 2");
}

static void comments(void)
{
    open_marked("  #[a\n\n    b|]#\n");
    ed.view->doc->language = &language_c;
    press("<C-c>");
    check_text(marked_text(), "  // #[a\n\n  //   b|]#\n");
    press("<C-c>");
    check_text(marked_text(), "  #[a\n\n    b|]#\n");
    press("O// x<ret>y<esc>");
    check_text(marked_text(), "  // x\n  // y#[\n|]#  a\n\n    b\n");
    close_editor();
}

static void comments_of_m68k(void)
{
    check_m68k("\t#[n|]#op\n", "<C-c>", "\t; #[n|]#op\n");
    check_m68k("\t; #[n|]#op\n", "<space>C", "\t#[n|]#op\n");
    check_m68k("#[*|]# a\n", "A<ret>b<esc>", "* a\n* b#[\n|]#");
    check_m68k("#[a|]#:\n", "o<tab>nop<esc>", "a:\n\tnop#[\n|]#");
}

static void undoing(void)
{
    check_keys("#[a|]#", "ixy<esc>u", "#[|a]#");
    check_keys("#[a|]#", "ixy<esc>uU", "xy#[|a]#");
    check_keys("#[a|]#", "ix<C-s>y<esc>u", "x#[|a]#");
    check_keys("#[a|]#bc", "dduu", "#[a|]#bc");
    check_keys("#[a|]#bc", "3d", "#[b|]#c");
}

static void repeating(void)
{
    check_keys("#[a|]#", "ix<esc>.", "xx#[|a]#");
    check_keys("#[a|]#", "ix<esc>3.", "xxxx#[|a]#");
    check_keys("#[a|]#\nb\n", "Ax<esc>j.", "ax\nbx#[\n|]#");
    check_keys("#[a|]#", "ix<esc>u.", "x#[|a]#");
    check_keys("#[a|]#b\nab\n", "Qrxl<lt>Qjghq", "xb\nx#[b|]#\n");
    // A macro that plays itself stops with a message.
    check_keys("#[a|]#bcd", "QlqQq", "ab#[c|]#d");
}

static void too_much(void)
{
    for (long nth = 1; nth < 40; nth++) {
        open_marked("#[abcd|]#");
        press("y99999999");
        mem_fail_at = nth;
        press("p");
        mem_fail_at = 0;
        long len = text_len(current_text());
        check(len == 4 + 4 * 100000L || (len == 4 && ed.status.len > 0 && ed.status_is_error));
        close_editor();
    }
}

// ---- Expected results below were taken from Helix 25.07.1

static void line_endings(void)
{
    check_keys("#[a|]#b\r\ncd\r\n", "Af(x)<esc>", "abf(x)#[\r\n|]#cd\r\n");
    check_keys("#[a|]#b\r\ncd\r\n", "A{<ret>x<esc>", "ab{\r\n    x#[\r\n|]#}\r\ncd\r\n");
    check_keys("#[a|]#b\r\n", "rx", "#[x|]#b\r\n");
    check_keys("#[a|]#b\r\ncd", "r<ret>", "#[\r\n|]#b\r\ncd");
    check_keys("#[a|]#\r\nb", "jax<esc>", "a\r\n#[bx|]#\r\n");
    check_keys("#[a|]#\r\nb\r\n", "%dObz<esc>", "bz#[\r\n|]#");
    check_keys("#[a|]#\r\nb\r\n", "o(<esc>", "a\r\n(#[)|]#\r\nb\r\n");
}

static void brackets(void)
{
    check_keys("#[.|]#\n", "i{<ret>x<esc>d", "{\n    x#[}|]#.\n");
    check_keys("#[.|]#\n", "i{<ret>x<ret>y<esc>", "{\n    x\n    y#[|\n]#}.\n");
    check_keys("#[a|]# b\n", "wi(<esc>", "(#[|a ]#b\n");
    check_keys("#[a|]#b\n", "li\"<esc>", "a\"#[|b]#\n");
}

static void select_mode(void)
{
    check_keys("#[a|]#bc def\n", "vlyl", "ab#[c|]# def\n");
    check_keys("#[a|]#bc def\n", "vldl", "c#[ |]#def\n");
    check_keys("#[a|]#bc def\n", "ylvlpl", "abc#[a|]# def\n");
    check_keys("#[a|]#bcd\n", "ylvl<A-c>x<esc>p", "axd#[a|]#\n");
    check_keys("#[a|]#bcd\n", "ylvl<A-d>p", "ad#[a|]#\n");
    check_keys("#[a|]#bc\n", "vlrxl", "xx#[c|]#\n");
    check_keys("#[a|]#bc\n", "vl~l", "AB#[c|]#\n");
}

static void changing_part_of_a_line(void)
{
    check_keys("#[o|]#ne two\n", "wvglc<esc>", "#[\n|]#");
    check_keys("#[a|]#\nb\n", "lvjcx<esc>", "ax#[|]#");
    check_keys("#[a|]#\n// b\n", "xcz<esc>", "z#[\n|]#// b\n");
}

static void pasting_lines(void)
{
    check_keys("#[a|]#\nb\nc\n", "xyjvjP", "a\na\nb#[\nc\n|]#");
    check_keys("#[a|]#\nb\nc\n", "xyjvjp", "a\nb#[\nc\n|]#a\n");
    check_keys("#[a|]# b c\n", "ylwCp", "a b #[a|]#c\n");
    check_keys("#[a|]#\nb\nc\nd\n", "xyC2jp", "a\nb\nc\n#(a\n|)#d\n#[a\n|]#");
    check_keys("#[a|]#bcdef\n", "yl2R", "a#[aa|]#cdef\n");
    check_keys("#[a|]#b\ncd\nef\n", "ylCCp", "ab#(a|)#\ncd#(a|)#\nef#[a|]#\n");
    check_keys("#[a|]#b\ncd\nef\n", "Cyl<A-,>jCCp", "ab\ncd#(a|)#\nef#[c|]#\n");
}

static void counts(void)
{
    check_keys("#[a|]#\n", "3>", "            #[a|]#\n");
    check_keys("#[ |]#       a\n", "2<lt>", "#[a|]#\n");
    check_keys("#[a|]#bc\n", "ddd3u", "#[a|]#bc\n");
    check_keys("#[a|]#bc\n", "ddd3u2U", "#[c|]#\n");
    check_keys("#[a|]#bcdef\n", "QdQ3q", "#[e|]#f\n");
}

static void indenting_lines(void)
{
    check_keys("#[\t|]#a\n\t\tb\n\t\tc\n", "j>", "\ta\n    #[\t|]#\tb\n\t\tc\n");
    check_keys("#[\t|]#a\n\t\tb\n\t\tc\n", "j<lt>", "\ta\n#[\t|]#b\n\t\tc\n");
    check_keys("#[a|]#b\n", "C>", "    #(a|)#b\n#[|]#");
    check_keys("#[ |]# \ta\n", "<lt>", "#[a|]#\n");
}

static void history(void)
{
    check_keys("#[a|]#bc\n", "dd<A-u>", "#[b|]#c\n");
    check_keys("#[a|]#bc\n", "dd<A-u><A-u><A-U>", "#[b|]#c\n");
    check_keys("#[a|]#bc\n", "dudu<A-u><A-u>", "#[a|]#bc\n");
    check_keys("#[a|]#bc\n", "dux<A-U>", "#[b|]#c\n");
}

static void other_insert_keys(void)
{
    check_keys("#[a|]#b\n", "yli<C-r>\"<esc>", "aa#[|b]#\n");
    check_keys("#[a|]#b\n", "i<C-d>x<esc>", "x#[b|]#\n");
    check_keys("#[o|]#ne two\n", "i<A-d>x<esc>", "x#[ |]#two\n");
    check_keys("#[o|]#ne two\n", "i<A-del>x<esc>", "x#[ |]#two\n");
    check_keys("#[a|]#bc\n", "i<right>x<left>y<esc>", "ay#[x|]#bc\n");
    check_keys("#[a|]#bc\ndef\n", "i<down>x<up>y<esc>", "ay#[b|]#c\nxdef\n");
    check_keys("#[a|]#bc\n", "i<end>x<home>y<esc>", "y#[a|]#bcx\n");
    check_keys("#[a|]#bcde\n", "llli<S-tab><esc>", "abc #[|d]#e\n");
    check_keys("#[\t|]#a\n\t\tb\n\t\tc\n", "i<S-tab><esc>", "    #[|\t]#a\n\t\tb\n\t\tc\n");
}

static void opening_lines(void)
{
    check_keys("#[{|]#\n}\n", "ox<esc>", "{\nx#[\n|]#}\n");
    check_keys("#[{|]#\n}\n", "jOx<esc>", "{\nx#[\n|]#}\n");
    check_keys("#[{|]#\n}\n", "Ox<esc>", "x#[\n|]#{\n}\n");
    check_keys("#[a|]#", "o<esc>.", "a\n#[\n|]#");
    check_keys("#[a|]#", "ox<esc>oy<esc>", "a\nx\ny#[|]#");
}

static void repeating_more(void)
{
    check_keys("#[a|]#\nb\n", "ix<esc>iy<esc>j.", "xya\nby#[|\n]#");
    // Helix leaves out what C-r put in; amix repeats it too.
    check_keys("#[a|]#b\n", "yli<C-r>\"-<esc>.", "aa-a-#[|b]#\n");
    check_keys("#[a|]#b\n", "ix<ret><esc>.", "x\nx\n#[|a]#b\n");
}

static void registers(void)
{
    check_keys("#[a|]#bc\n", "\"aQlQ\"aq", "ab#[c|]#\n");
    check_keys("#[a|]#bc\n", "\"_dp", "#[b|]#c\n");
    check_keys("#[a|]#bc\n", "\"ayl\"_dl\"ap", "ac\n#[a|]#");
    check_keys("#[a|]#bc\n", "C\"#p", "a#(1|)#bc\n#[2|]#");
    check_keys("#[a|]#b\nab\nab\n", "CC\"#P", "#(1|)#ab\n#(2|)#ab\n#[3|]#ab\n");
    check_keys("#[a|]#bc\n", "vl\".p", "#[ab|]#abc\n");
    check_keys("#[a|]#bcdef\n", "\"aQlQ\"bQ\"aqQgh\"bqr#", "a#[#|]#cdef\n");
    check_keys("#[a|]#bc\n", "3\"<esc>l", "a#[b|]#c\n");
}

static void macros_into_insert(void)
{
    check_keys("#[i|]#hello\nabc\n", "ghvgl\"@y<esc>jghqZ<esc>.", "ihello\nhelloZhelloZ#[|a]#bc\n");
}

static void numbers(void)
{
    check_keys("#[0|]#o17\n", "e<C-a>", "#[0o20|]#\n");
    check_keys("#[0|]#b101\n", "e<C-a>", "#[0b110|]#\n");
    check_keys("#[0|]#x00\n", "e<C-x>", "#[0x00|]#\n");
    check_keys("#[0|]#xffffffffffffffff\n", "e<C-x>", "#[0xfffffffffffffffe|]#\n");
    check_keys("#[9|]#9999999999999999999\n", "e<C-a>", "#[99999999999999999999|]#\n");
    check_keys("#[-|]#0x10\n", "vgl<C-a>", "#[-0x10|]#\n");
    check_keys("#[1|]#_000\n", "vgl<C-a>", "#[1_001|]#\n");
    check_keys("#[0|]#x00_ff\n", "vgl<C-a>", "#[0x01_00|]#\n");
    check_keys("#[0|]#xAb\n", "e<C-a>", "#[0xac|]#\n");
    check_keys("#[0|]#xABc\n", "e<C-a>", "#[0xABD|]#\n");
    check_keys("#[9|]#_999\n", "vgl<C-a>", "#[10_000|]#\n");
    check_keys("#[-|]#1\n", "vgl3<C-a>", "#[2|]#\n");
    check_keys("#[-|]#007\n", "vgl<C-a>", "#[-006|]#\n");
    check_keys("#[5|]#\n", "9<C-x>", "#[-4|]#\n");
    check_keys("#[1|]#_\n", "vgl<C-a>", "#[1_|]#\n");
    check_keys("#[0|]#\n", "<C-x>", "#[-1|]#\n");
}

static void typing_over(void)
{
    check_keys("#[a|]#b\n", "r<backspace>", "#[a|]#b\n");
    check_keys("#[a|]#b\n", "r<tab>", "#[\t|]#b\n");
    check_keys("#[a|]#bc\n", "<C-c>", "# #[a|]#bc\n");
    check_keys("#[a|]#bc\n", "<C-c><C-c>", "#[a|]#bc\n");
}

static void blank_lines(void)
{
    check_keys("#[ |]#  \n", "Ix<esc>", "x#[ |]#  \n");
}

static void check_tabbed(const char *before, const char *keys, const char *after, int line)
{
    open_marked(before);
    ed.view->doc->indent_with_tabs = true;
    press(keys);
    check_same(marked_text(), after, __FILE__, line);
    close_editor();
}

static void indenting_with_tabs(void)
{
    check_tabbed("#[a|]#\n", "2>", "\t\t#[a|]#\n", __LINE__);
    check_tabbed("\t\t#[a|]#\n", "<lt>", "\t#[a|]#\n", __LINE__);
    check_tabbed("a#[b|]#\n", "i<tab><esc>", "a\t#[|b]#\n", __LINE__);
    check_tabbed("#[\n|]#", "i{<ret>x<esc>", "{\n\tx#[|\n]#}\n", __LINE__);
}

// Three selections, as with two both directions look the same.
static void rotating(void)
{
    check_keys("#(a|)# #[b|]# #(c|)#", "<A-)>", "#(c|)# #(a|)# #[b|]#");
    check_keys("#(a|)# #[b|]# #(c|)#", "<A-(>", "#[b|]# #(c|)# #(a|)#");
    // The one at the end of the file has no text, so the two become one.
    check_keys("#[\n|]#", "C)<A-)>", "#[|]#");
}

static void aligning(void)
{
    check_keys("a#(b|)#c#(d|)#\n  a#(b|)#cc#[d|]#\n", "&", "a  #(b|)#c #(d|)#\n  a#(b|)#cc#[d|]#\n");
}

static void several_on_one_line(void)
{
    check_keys("#(a|)# #[b|]#\n", ">", "    #(a|)# #[b|]#\n");
}

// The first deletes the text in which the selections of the others begin.
static void deleting_beside_other_cursors(void)
{
    check_keys("#[one|]# #(two|)# #(three|)#\nx\n", "a<C-k><esc>", "#[one|]#x\n");
    check_keys("#[one|]# #(two|)# #(three|)#\nx\n", "a<C-k><esc>d", "#[x|]#\n");
    check_keys("#[one|]# #(two|)# #(three|)# four\n", "a<A-d><esc>", "#[one|]#\n");
}

static void utf8_is_left_alone(void)
{
    check_keys("#[caf\xc3\xa9 \xe9|]#", "~", "#[CAF\xc3\xa9 \xc9|]#");
}

static void no_room_for_new_lines(void)
{
    open_marked("#[a|]#\n");
    press("99999o");
    check(ed.mode == MODE_NORMAL && ed.status_is_error);
    check_text(marked_text(), "#[a|]#\n");
    close_editor();
}

static void block_comments(void)
{
    check_c("#[a |]#b\n", "<space>C", "#[/* a */|]# b\n");
    check_c("#[/* a */|]# b\n", "<space>C", "#[a|]# b\n");
    check_c("#[/*a*/|]# b\n", "<space>C", "#[a|]# b\n");
    check_c("#[/*/|]#\n", "<space>C", "#[/* /*/ */|]#\n");
    check_c("#[/**/|]#a\n", "<space>C", "#[a|]#\n");
    check_c("#[a\n\nb\n|]#c\n", "<space>C", "#[/* a\n\nb */|]#\nc\n");
    check_c("a#[ |]#b\n", "<space>C", "a#[ |]#b\n");
    check_c("#[|abc]# d\n", "<space>C", "#[/* abc */|]# d\n");
    // All of them are in one, or those that aren't get one.
    check_c("#[/* a */|]# #(/* b */|)#\n", "<space>C", "#[a|]# #(b|)#\n");
    check_c("#[/* a */|]# #(b|)#\n", "<space>C", "#[/* a */|]# #(/* b */|)#\n");
    check_c("#[a|]#\r\nb\r\n", "x<space>C", "#[/* a */|]#\r\nb\r\n");
    // C-c takes away what is there, and makes the other kind.
    check_c("/* #[a|]# */\n", "<C-c>", "#[a|]#\n");
    check_c("#[/* a */|]# b\n", "<space>c", "#[a|]# b\n");
    check_c("#[/* a */|]#\n", "<space><A-c>", "// #[/* a */|]#\n");
    check_c("#[/* a */\n\n/* b */|]#\n", "<C-c>", "#[a\n\nb|]#\n");
    check_c("#[/* a */\nb|]#\n", "<C-c>", "// #[/* a */\n// b|]#\n");
    // Python has none, and plain text has these.
    check_python("#[a|]# b\n", "<space>C", "# #[a|]# b\n");
    check_keys("#[a|]# b\n", "<space>C", "#[/* a */|]# b\n");
}

void tests(void)
{
    typing_text();
    pairs();
    indenting();
    deleting_while_typing();
    deleting_and_pasting();
    rewriting();
    comments();
    comments_of_m68k();
    undoing();
    repeating();
    too_much();
    line_endings();
    brackets();
    select_mode();
    changing_part_of_a_line();
    pasting_lines();
    counts();
    indenting_lines();
    history();
    other_insert_keys();
    opening_lines();
    repeating_more();
    registers();
    macros_into_insert();
    numbers();
    typing_over();
    blank_lines();
    indenting_with_tabs();
    rotating();
    aligning();
    several_on_one_line();
    deleting_beside_other_cursors();
    utf8_is_left_alone();
    no_room_for_new_lines();
    block_comments();
}
