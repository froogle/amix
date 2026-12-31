// Moving and selecting.
#include "typing.h"

static void characters_and_lines(void)
{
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

static void places(void)
{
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
    press("<C-b>");
    check(ed.view->top == 0);
    ed.settings.scrolloff = 999;
    press("10gg");
    check(text_line_of(t, ed.view->top) == 4);
    close_editor();
}

void tests(void)
{
    characters_and_lines();
    words();
    finding_characters();
    places();
    lines();
    many_ranges();
    wrapped_lines();
    scrolling();
}
