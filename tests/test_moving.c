// Moving and selecting.
#include <string.h>

#include "labels.h"
#include "typing.h"

static void characters_and_lines(void)
{
    // A count may also come after the first key of two.
    check_keys("a\nb\n#[c|]#\nd", "g2g", "a\n#[b|]#\nc\nd");
    check_keys("#[a|]#bc", "g3|", "ab#[c|]#");
    check_keys("#[a|]#\n\nb\n\nc", "]2p", "#[a\n\nb\n\n|]#c");
    check_keys("#[a|]#bc\nde", "lll", "abc#[\n|]#de");
    check_keys("#[a|]#bc\nde", "4lh", "abc#[\n|]#de");
    check_keys("ab#[c|]#", "llll", "abc#[|]#");
    check_keys("#[a|]#\r\nb", "ll", "a\r\n#[b|]#");
    check_keys("#[|]#", "hjklwbe", "#[|]#");
    check_keys("abc#[d|]#\nx\nabcd", "jj", "abcd\nx\nabc#[d|]#");
    check_keys("abc#[d|]#\nx\nabcd", "jhj", "abcd\nx\n#[a|]#bcd");
    check_keys("#[a|]#\n", "jj", "a\n#[|]#");
    check_keys("\t#[a|]#\n12345678", "j", "\ta\n1234#[5|]#678");
}

static void words(void)
{
    check_keys("#[o|]#ne two", "w", "#[one |]#two");
    check_keys("#[o|]#ne two", "ww", "one #[two|]#");
    check_keys("#[o|]#ne two", "e", "#[one|]# two");
    check_keys("#[o|]#ne two", "ee", "one#[ two|]#");
    check_keys("one tw#[o|]#", "b", "one #[|two]#");
    check_keys("one tw#[o|]#", "bb", "#[|one ]#two");
    check_keys("#[a|]#.b c", "w", "a#[.|]#b c");
    check_keys("#[a|]#.b c", "W", "#[a.b |]#c");
    check_keys("#[a|]#\n\nb", "w", "a\n\n#[b|]#");
    check_keys("#[o|]#ne two six", "2w", "one #[two |]#six");
    check_keys("#[o|]#ne two six", "v2w", "#[one two |]#six");
    check_keys("one t#[wo|]#", "vb", "one #[|tw]#o");
}

static void finding_characters(void)
{
    check_keys("#[a|]#bcbd", "fb", "#[ab|]#cbd");
    check_keys("#[a|]#bcbd", "2fb", "#[abcb|]#d");
    check_keys("#[a|]#bcbd", "fb<A-.>", "a#[bcb|]#d");
    check_keys("#[a|]#bcbd", "tb", "#[abc|]#bd");
    check_keys("#[a|]#cb\nd", "f<ret>", "#[acb\n|]#d");
    check_keys("abc#[d|]#", "Fb", "a#[|bcd]#");
    check_keys("abc#[d|]#", "Tb", "ab#[|cd]#");
    check_keys("#[a|]#bc", "fz", "#[a|]#bc");
    check_keys("#[a|]#bc", "f<esc>l", "a#[b|]#c");
}

static void modes(void)
{
    check_keys("#[a|]#bcd", "vl<esc>l", "ab#[c|]#d");
    check_keys("#[a|]#bcd", "vlvl", "ab#[c|]#d");
    check_keys("#[a|]#\n", "vj", "#[a|]#\n");
    check_keys("#[a|]#bc", "9999999999l", "abc#[|]#");
}

static void repeated_finds(void)
{
    check_keys("#[a|]#bcbdbebf", "2fb<A-.>", "abc#[bdbeb|]#f");
    check_keys("#[a|]#bcbdbebf", "fb3<A-.>", "abcbd#[beb|]#f");
    check_keys("#[a|]#bcbd", "fbf<esc><A-.>", "a#[bcb|]#d");
}

static void places(void)
{
    check_keys("\t#[a|]#bcdef", "3g|", "\ta#[b|]#cdef");
    check_keys("  #[ |]# \n", "gs", "  #[ |]# \n");
    check_keys("  ab#[c|]#\n", "gh", "#[ |]# abc\n");
    check_keys("#[ |]# abc\n", "gl", "  ab#[c|]#\n");
    check_keys("#[ |]# abc\n", "gs", "  #[a|]#bc\n");
    check_keys("#[a|]#bc", "2g|", "a#[b|]#c");
    check_keys("#[a|]#\nb\nc\n", "ge", "a\nb\n#[c|]#\n");
    check_keys("a\nb\n#[c|]#\n", "gg", "#[a|]#\nb\nc\n");
    check_keys("#[a|]#\nb\nc\n", "2gg", "a\n#[b|]#\nc\n");
    check_keys("#[a|]#\nb\nc\n", "99G", "a\nb\n#[c|]#\n");
    check_keys("#[\n|]#a", "gl", "#[\n|]#a");
}

static void lines(void)
{
    check_keys("a#[b|]#c\nd\ne", "x", "#[abc\n|]#d\ne");
    check_keys("a#[b|]#c\nd\ne", "xx", "#[abc\nd\n|]#e");
    check_keys("a#[b|]#c\nd\ne", "3x", "#[abc\nd\ne|]#");
    check_keys("a#[|bc\nd]#\ne", "X", "#[|abc\nd\n]#e");
    check_keys("a#[bc\nd\ne|]#f", "<A-x>", "abc\n#[d\n|]#ef");
    check_keys("a#[bc\nd\ne|]#f", "<A-s>", "a#[bc|]#\n#(d|)#\n#(e|)#f");
}

static void many_ranges(void)
{
    check_keys("#[a|]#b#(c|)#d#(e|)#", "(", "#(a|)#b#(c|)#d#[e|]#");
    check_keys("#[a|]#b#(c|)#d#(e|)#", ")", "#(a|)#b#[c|]#d#(e|)#");
    check_keys("#(a|)##(b|)#c#[d|]#", "<A-_>", "#(ab|)#c#[d|]#");
    check_keys("#(|a)#b#[|c]#", "<A-minus>", "#[|abc]#");
    check_keys("#(ab|)#\n#[  |]#\n#(cd|)#\n", "_", "#(ab|)#\n  \n#[cd|]#\n");
    check_keys("#[a\nb|]#\nc\nd\n", "C", "#(a\nb|)#\n#[c\nd|]#\n");
    check_keys("a#[b|]#c\n", "<A-x>", "a#[b|]#c\n");
    check_keys("#[ab|]#\n\nabc", "C", "#(ab|)#\n\n#[ab|]#c");
    check_keys("ab\n\n#[ab|]#c", "<A-C>", "#[ab|]#\n\n#(ab|)#c");
    check_keys("#(a|)#b #[c|]#d", "vl", "#(ab|)# #[cd|]#");
    check_keys("#(a|)#b#[c|]#d", "hh", "#[a|]#bcd");
    check_keys("#(a|)#b#[c|]#d", ",", "ab#[c|]#d");
    check_keys("#(a|)#b#[c|]#d", "<A-,>", "#[a|]#bcd");
    check_keys("#(a|)#b#[c|]#d", ")", "#[a|]#b#(c|)#d");
    check_keys("#(a|)#b#[c|]#d", "3(", "#[a|]#b#(c|)#d");
    check_keys("#(a|)#b#[c|]#d", "<A-minus>", "#[abc|]#d");
    check_keys("#(a|)##[b|]#c#(d|)#", "<A-_>", "#[ab|]#c#(d|)#");
    check_keys("#( a |)#b#[  |]#c", "_", " #[a|]# b  c");
    check_keys("#[ab|]#c", "<A-;>", "#[|ab]#c");
    check_keys("#[|ab]#c", "<A-:>;", "a#[b|]#c");
    check_keys("a#[b|]#c", "%", "#[abc|]#");
}

static void wrapped_lines(void)
{
    // 40 columns: the second row holds "five six" after a two-column marker.
    open_marked("#[o|]#ne two three four one two three four five six\nx");
    ed.settings.soft_wrap = true;
    press("j");
    check_text(marked_text(), "one two three four one two three four #[f|]#ive six\nx");
    press("j");
    check_text(marked_text(), "one two three four one two three four five six\n#[x|]#");
    press("kk");
    check_text(marked_text(), "#[o|]#ne two three four one two three four five six\nx");
    press("gj");
    check_text(marked_text(), "one two three four one two three four five six\n#[x|]#");
    close_editor();
}

// A long line isn't wrapped, and its tabs are one column wide.
static void very_long_lines(void)
{
    static char line[LONG_LINE + 3];
    memset(line, '\t', LONG_LINE + 1);
    strcpy(line + LONG_LINE + 1, "\n");
    open_marked(line);
    ed.settings.soft_wrap = true;
    press("600lj");
    check(text_line_of(current_text(), selection_primary(&ed.view->selection).anchor) == 1);
    press("k");
    check(selection_primary(&ed.view->selection).anchor == 600);
    press("gl");
    check(ed.view->left == LONG_LINE - 40 + 5 + 1);
    press("j");
    check(ed.view->left == 0);
    close_editor();
}

static void odd_wrapping(void)
{
    // A word too long to move whole is cut, and rows keep the line's indent.
    open_marked("  #[a|]#bcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz 1\n");
    ed.settings.soft_wrap = true;
    press("j");
    // Row one holds 37 letters. Row two begins at column 4, under the cursor's 2.
    check(selection_primary(&ed.view->selection).anchor == 39);
    close_editor();
}

static void scrolling_sideways(void)
{
    open_marked("#[1|]#23456789 123456789 123456789 123456789 123456789 123456789 ");
    press("50l");
    check(ed.view->left == 50 - 40 + 5 + 1);
    press("40h");
    check(ed.view->left == 5);
    press("gh");
    check(ed.view->left == 0);
    close_editor();
}

static void paging_at_the_top(void)
{
    check_keys("#[1|]#\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n", "<C-b>", "#[1|]#\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n");
}

static void scrolling(void)
{
    open_marked("#[1|]#\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n");
    Text *t = current_text();
    ed.settings.scrolloff = 2;
    press("7j");
    check(text_line_of(t, ed.view->top) == 0);
    press("j");
    check(text_line_of(t, ed.view->top) == 1);
    press("<C-d>");
    check(text_line_of(t, ed.view->top) == 6);
    check(text_line_of(t, selection_primary(&ed.view->selection).anchor) == 13);
    press("gt");
    check(text_line_of(t, selection_primary(&ed.view->selection).anchor) == 8);
    press("gb");
    check(text_line_of(t, selection_primary(&ed.view->selection).anchor) == 13);
    press("gc");
    check(text_line_of(t, selection_primary(&ed.view->selection).anchor) == 10);
    press("<C-f>");
    check(text_line_of(t, ed.view->top) == 16);
    check(text_line_of(t, selection_primary(&ed.view->selection).anchor) == 18);
    press("<C-b><C-b>");
    check(ed.view->top == 0);
    check(text_line_of(t, selection_primary(&ed.view->selection).anchor) == 7);
    press("<C-d><C-u>");
    check(ed.view->top == 0);
    ed.settings.scrolloff = 999;
    press("10gg");
    check(text_line_of(t, ed.view->top) == 5);
    close_editor();
}

static void going_to_a_label(void)
{
    static const char text[] = "abc #[d|]#e fghi\nj kl mno\n";
    check_keys(text, "gwaa", "abc de #[fghi|]#\nj kl mno\n");
    check_keys(text, "gwab", "#[abc|]# de fghi\nj kl mno\n");
    check_keys(text, "gwad", "abc de fghi\nj kl #[mno|]#\n");
    check_keys(text, "vgwaa", "abc #[de fghi|]#\nj kl mno\n");
    check_keys(text, "vgwab", "#[|abc d]#e fghi\nj kl mno\n");
    check_keys("ab #[|cd]# ef", "vgwaa", "ab #[cd ef|]#");
    check_keys("ab c#[d|]#", "gwaa", "#[ab|]# cd");
    check_keys("ab#[ |]#cd", "gwaa", "ab #[cd|]#");
    // No such label. The first letter alone can say so, and then the next key
    // is a command again.
    check_keys(text, "gwaed", "abc #[e|]# fghi\nj kl mno\n");
    check_keys(text, "gwzd", "abc #[e|]# fghi\nj kl mno\n");
    check_keys(text, "gwa<esc>d", "abc #[e|]# fghi\nj kl mno\n");
    check_keys("#[a|]# b\n", "gwd", "#[ |]#b\n");
    // Only words in the window have one: ten lines, and one below them.
    static const char twenty[] = "#[a|]#b\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\n";
    check_keys(twenty, "gwakd", "#[b|]#\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\nab\n");
    open_marked(twenty);
    press("gegw");
    check(labels.count > 1 && labels.count <= 10);
    close_editor();
}

void tests(void)
{
    going_to_a_label();
    characters_and_lines();
    words();
    modes();
    finding_characters();
    repeated_finds();
    places();
    lines();
    many_ranges();
    wrapped_lines();
    odd_wrapping();
    very_long_lines();
    paging_at_the_top();
    scrolling();
    scrolling_sideways();
}
