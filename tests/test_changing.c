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
    check_keys("  f#[\n|]#", "i {<ret>x<esc>", "  f {\n      x#[|\n  }]#\n");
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

void tests(void)
{
    typing_text();
    pairs();
    indenting();
    deleting_while_typing();
    deleting_and_pasting();
    rewriting();
    comments();
    undoing();
    repeating();
    too_much();
}
