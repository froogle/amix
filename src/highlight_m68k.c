// The colours of 680x0 assembly in Motorola syntax. Helix doesn't have it, so
// they are chosen to look like those it gives other assembly. What is a label,
// an operand or a comment is so to vasm too.
#include <string.h>

#include "highlight_words.h"
#include "line_state.h"

// ---- Words

// What comes with an instruction or directive.
typedef enum {
    OPERANDS,
    NO_OPERANDS,   // so all that follows is a comment
    REM,           // the same, and the lines below it too
    FILE_NAME,     // which may have no quotes
    GIVES_A_VALUE, // to the name before it
    MACRO,         // its name is before it, or else after it
} Role;

#define PLAIN(name) {name, SYN_FUNCTION, OPERANDS}
#define ALONE(name) {name, SYN_FUNCTION, NO_OPERANDS}
#define JUMP(name) {name, SYN_CONTROL, OPERANDS}

static const Word instructions[] = {
    PLAIN("abcd"), PLAIN("add"), PLAIN("adda"), PLAIN("addi"), PLAIN("addq"), PLAIN("addx"), PLAIN("and"), PLAIN("andi"),
    PLAIN("asl"), PLAIN("asr"), PLAIN("bchg"), PLAIN("bclr"), PLAIN("bfchg"), PLAIN("bfclr"), PLAIN("bfexts"),
    PLAIN("bfextu"), PLAIN("bfffo"), PLAIN("bfins"), PLAIN("bfset"), PLAIN("bftst"), PLAIN("bgnd"), PLAIN("bkpt"),
    PLAIN("bset"), PLAIN("btst"), PLAIN("callm"), PLAIN("cas"), PLAIN("cas2"), PLAIN("chk"), PLAIN("chk2"),
    PLAIN("cinva"), PLAIN("cinvl"), PLAIN("cinvp"), PLAIN("clr"), PLAIN("cmp"), PLAIN("cmp2"), PLAIN("cmpa"),
    PLAIN("cmpi"), PLAIN("cmpm"), PLAIN("cpusha"), PLAIN("cpushl"), PLAIN("cpushp"), PLAIN("divs"), PLAIN("divsl"),
    PLAIN("divu"), PLAIN("divul"), PLAIN("eor"), PLAIN("eori"), PLAIN("exg"), PLAIN("ext"), PLAIN("extb"),
    ALONE("illegal"), PLAIN("lea"), PLAIN("link"), PLAIN("lpstop"), PLAIN("lsl"), PLAIN("lsr"), PLAIN("move"),
    PLAIN("move16"), PLAIN("movea"), PLAIN("movec"), PLAIN("movem"), PLAIN("movep"), PLAIN("moveq"), PLAIN("moves"),
    PLAIN("muls"), PLAIN("mulu"), PLAIN("nbcd"), PLAIN("neg"), PLAIN("negx"), ALONE("nop"), PLAIN("not"), PLAIN("or"),
    PLAIN("ori"), PLAIN("pack"), PLAIN("pea"), PLAIN("plpar"), PLAIN("plpaw"), ALONE("reset"), PLAIN("rol"), PLAIN("ror"),
    PLAIN("roxl"), PLAIN("roxr"), PLAIN("sbcd"), PLAIN("stop"), PLAIN("sub"), PLAIN("suba"), PLAIN("subi"), PLAIN("subq"),
    PLAIN("subx"), PLAIN("swap"), PLAIN("tas"), PLAIN("trap"), ALONE("trapv"), PLAIN("tst"), PLAIN("unlk"), PLAIN("unpk"),
    JUMP("bra"), JUMP("bsr"), JUMP("dbra"), JUMP("jmp"), JUMP("jsr"),
    {"rtd", SYN_RETURN, OPERANDS}, {"rte", SYN_RETURN, NO_OPERANDS}, {"rtm", SYN_RETURN, OPERANDS},
    {"rtr", SYN_RETURN, NO_OPERANDS}, {"rts", SYN_RETURN, NO_OPERANDS},
    // The memory unit.
    PLAIN("pflush"), ALONE("pflusha"), ALONE("pflushan"), PLAIN("pflushn"), PLAIN("pflushr"), PLAIN("pflushs"),
    PLAIN("ploadr"), PLAIN("ploadw"), PLAIN("pmove"), PLAIN("pmovefd"), PLAIN("prestore"), PLAIN("psave"), PLAIN("ptestr"),
    PLAIN("ptestw"), PLAIN("pvalid"),
    // Floating point.
    PLAIN("fabs"), PLAIN("facos"), PLAIN("fadd"), PLAIN("fasin"), PLAIN("fatan"), PLAIN("fatanh"), PLAIN("fcmp"),
    PLAIN("fcos"), PLAIN("fcosh"), PLAIN("fdabs"), PLAIN("fdadd"), PLAIN("fddiv"), PLAIN("fdiv"), PLAIN("fdmove"),
    PLAIN("fdmul"), PLAIN("fdneg"), PLAIN("fdsqrt"), PLAIN("fdsub"), PLAIN("fetox"), PLAIN("fetoxm1"), PLAIN("fgetexp"),
    PLAIN("fgetman"), PLAIN("fint"), PLAIN("fintrz"), PLAIN("flog10"), PLAIN("flog2"), PLAIN("flogn"), PLAIN("flognp1"),
    PLAIN("fmod"), PLAIN("fmove"), PLAIN("fmovecr"), PLAIN("fmovem"), PLAIN("fmul"), PLAIN("fneg"), ALONE("fnop"),
    PLAIN("frem"), PLAIN("frestore"), PLAIN("fsabs"), PLAIN("fsadd"), PLAIN("fsave"), PLAIN("fscale"), PLAIN("fsdiv"),
    PLAIN("fsgldiv"), PLAIN("fsglmul"), PLAIN("fsin"), PLAIN("fsincos"), PLAIN("fsinh"), PLAIN("fsmove"), PLAIN("fsmul"),
    PLAIN("fsneg"), PLAIN("fsqrt"), PLAIN("fssqrt"), PLAIN("fssub"), PLAIN("fsub"), PLAIN("ftan"), PLAIN("ftanh"),
    PLAIN("ftentox"), PLAIN("ftst"), PLAIN("ftwotox"),
};
static WordList instruction_list = {instructions, sizeof instructions / sizeof *instructions, {0}, false};

#define DIRECTIVE(name) {name, SYN_DIRECTIVE, OPERANDS}
#define ALONE_DIRECTIVE(name) {name, SYN_DIRECTIVE, NO_OPERANDS}
#define VALUE(name) {name, SYN_DIRECTIVE, GIVES_A_VALUE}
#define IF(name) {name, SYN_CONDITIONAL, OPERANDS}

static const Word directives[] = {
    VALUE("equ"), VALUE("equr"), VALUE("fequ"), VALUE("fequr"), VALUE("fo"), VALUE("freg"), VALUE("reg"), VALUE("rs"),
    VALUE("set"), VALUE("so"),
    {"macro", SYN_DIRECTIVE, MACRO}, ALONE_DIRECTIVE("endm"), ALONE_DIRECTIVE("mexit"),
    {"rem", SYN_DIRECTIVE, REM}, ALONE_DIRECTIVE("comment"),
    {"include", SYN_IMPORT, FILE_NAME}, {"incbin", SYN_IMPORT, FILE_NAME}, {"incdir", SYN_IMPORT, FILE_NAME},
    {"image", SYN_IMPORT, FILE_NAME},
    {"rept", SYN_REPEAT, OPERANDS}, {"endr", SYN_REPEAT, NO_OPERANDS},
    IF("if"), IF("if1"), IF("if2"), IF("ifb"), IF("ifc"), IF("ifd"), IF("ifeq"), IF("ifge"), IF("ifgt"), IF("ifle"),
    IF("iflt"), IF("ifmacrod"), IF("ifmacrond"), IF("ifmi"), IF("ifnb"), IF("ifnc"), IF("ifnd"), IF("ifne"), IF("ifp1"),
    IF("ifpl"), IF("iif"), IF("elif"), {"else", SYN_CONDITIONAL, NO_OPERANDS},
    {"elseif", SYN_CONDITIONAL, NO_OPERANDS}, {"endc", SYN_CONDITIONAL, NO_OPERANDS}, {"endif", SYN_CONDITIONAL, NO_OPERANDS},
    DIRECTIVE("dc"), DIRECTIVE("db"), DIRECTIVE("dw"), DIRECTIVE("dl"), DIRECTIVE("ds"), DIRECTIVE("dx"), DIRECTIVE("dr"),
    DIRECTIVE("dcb"), DIRECTIVE("blk"), DIRECTIVE("cargs"), DIRECTIVE("cnop"), DIRECTIVE("align"), ALONE_DIRECTIVE("even"),
    ALONE_DIRECTIVE("odd"), DIRECTIVE("section"), DIRECTIVE("bss"), DIRECTIVE("bss_c"), DIRECTIVE("bss_f"),
    DIRECTIVE("code"), DIRECTIVE("code_c"), DIRECTIVE("code_f"), DIRECTIVE("cseg"), DIRECTIVE("data"), DIRECTIVE("data_c"),
    DIRECTIVE("data_f"), DIRECTIVE("dseg"), DIRECTIVE("text"), DIRECTIVE("pushsection"), DIRECTIVE("popsection"),
    DIRECTIVE("offset"), DIRECTIVE("org"), DIRECTIVE("rorg"), DIRECTIVE("load"), DIRECTIVE("comm"), DIRECTIVE("public"),
    DIRECTIVE("xdef"), DIRECTIVE("xref"), DIRECTIVE("nref"), DIRECTIVE("entry"), DIRECTIVE("extrn"), DIRECTIVE("global"),
    DIRECTIVE("import"), DIRECTIVE("export"), DIRECTIVE("local"), DIRECTIVE("weak"), DIRECTIVE("jumperr"),
    DIRECTIVE("jumpptr"), DIRECTIVE("rsreset"), DIRECTIVE("rsset"), DIRECTIVE("rseven"), DIRECTIVE("clrso"),
    DIRECTIVE("setso"), DIRECTIVE("clrfo"), DIRECTIVE("setfo"), DIRECTIVE("inline"), DIRECTIVE("einline"), DIRECTIVE("end"),
    DIRECTIVE("fail"), DIRECTIVE("assert"), DIRECTIVE("echo"), DIRECTIVE("printt"), DIRECTIVE("printv"), DIRECTIVE("idnt"),
    DIRECTIVE("ttl"), DIRECTIVE("list"), DIRECTIVE("nolist"), DIRECTIVE("module"), DIRECTIVE("llen"), DIRECTIVE("plen"),
    DIRECTIVE("page"), DIRECTIVE("nopage"), DIRECTIVE("spc"), DIRECTIVE("output"), DIRECTIVE("opt"), DIRECTIVE("machine"),
    DIRECTIVE("mask2"), DIRECTIVE("mc68000"), DIRECTIVE("mc68010"), DIRECTIVE("mc68020"), DIRECTIVE("mc68030"),
    DIRECTIVE("mc68040"), DIRECTIVE("mc68060"), DIRECTIVE("cpu32"), DIRECTIVE("fpu"), DIRECTIVE("near"), DIRECTIVE("far"),
    DIRECTIVE("initnear"), DIRECTIVE("basereg"), DIRECTIVE("endb"), DIRECTIVE("auto"), DIRECTIVE("debug"),
    DIRECTIVE("symdebug"), DIRECTIVE("dsource"), DIRECTIVE("msource"), DIRECTIVE("vdebug"),
};
static WordList directive_list = {directives, sizeof directives / sizeof *directives, {0}, false};

// The ends of beq, dbeq, seq and trapeq, and of fbeq and the like.
enum { FOR_INTEGERS = 1, FOR_FLOATS = 2 };
#define INTEGER(name) {name, 0, FOR_INTEGERS}
#define FLOAT(name) {name, 0, FOR_FLOATS}
#define BOTH(name) {name, 0, FOR_INTEGERS | FOR_FLOATS}

static const Word conditions[] = {
    BOTH("eq"), BOTH("ne"), BOTH("ge"), BOTH("gt"), BOTH("le"), BOTH("lt"), BOTH("f"), BOTH("t"),
    INTEGER("cc"), INTEGER("cs"), INTEGER("hi"), INTEGER("hs"), INTEGER("lo"), INTEGER("ls"), INTEGER("mi"), INTEGER("pl"),
    INTEGER("vc"), INTEGER("vs"),
    FLOAT("gl"), FLOAT("gle"), FLOAT("nge"), FLOAT("ngl"), FLOAT("ngle"), FLOAT("ngt"), FLOAT("nle"), FLOAT("nlt"),
    FLOAT("oge"), FLOAT("ogl"), FLOAT("ogt"), FLOAT("ole"), FLOAT("olt"), FLOAT("or"), FLOAT("seq"), FLOAT("sf"),
    FLOAT("sne"), FLOAT("st"), FLOAT("ueq"), FLOAT("uge"), FLOAT("ugt"), FLOAT("ule"), FLOAT("ult"), FLOAT("un"),
};
static WordList condition_list = {conditions, sizeof conditions / sizeof *conditions, {0}, false};

static const struct {
    const char *start;
    Word word;
    int conditions;
} conditionals[] = {
    {"b", JUMP(""), FOR_INTEGERS}, {"db", JUMP(""), FOR_INTEGERS}, {"s", PLAIN(""), FOR_INTEGERS},
    {"trap", JUMP(""), FOR_INTEGERS}, {"fb", JUMP(""), FOR_FLOATS}, {"fdb", JUMP(""), FOR_FLOATS},
    {"fs", PLAIN(""), FOR_FLOATS}, {"ftrap", JUMP(""), FOR_FLOATS},
};

#define REGISTER(name) {name, SYN_CONSTANT_BUILTIN, 0}

static const Word registers[] = {
    REGISTER("d0"), REGISTER("d1"), REGISTER("d2"), REGISTER("d3"), REGISTER("d4"), REGISTER("d5"), REGISTER("d6"),
    REGISTER("d7"), REGISTER("a0"), REGISTER("a1"), REGISTER("a2"), REGISTER("a3"), REGISTER("a4"), REGISTER("a5"),
    REGISTER("a6"), REGISTER("a7"), REGISTER("sp"), REGISTER("pc"), REGISTER("zpc"), REGISTER("ccr"), REGISTER("sr"),
    REGISTER("fp0"), REGISTER("fp1"), REGISTER("fp2"), REGISTER("fp3"), REGISTER("fp4"), REGISTER("fp5"), REGISTER("fp6"),
    REGISTER("fp7"), REGISTER("fpcr"), REGISTER("fpsr"), REGISTER("fpiar"), REGISTER("usp"), REGISTER("ssp"),
    REGISTER("msp"), REGISTER("isp"), REGISTER("vbr"), REGISTER("sfc"), REGISTER("dfc"), REGISTER("cacr"), REGISTER("caar"),
    REGISTER("tc"), REGISTER("tt0"), REGISTER("tt1"), REGISTER("itt0"), REGISTER("itt1"), REGISTER("dtt0"),
    REGISTER("dtt1"), REGISTER("crp"), REGISTER("srp"), REGISTER("urp"), REGISTER("mmusr"), REGISTER("buscr"),
    REGISTER("pcr"),
};
static WordList register_list = {registers, sizeof registers / sizeof *registers, {0}, false};

#define LONGEST_WORD 11

// Copies a word in small letters. Gives 0 when it is too long to be one we know.
static int in_small_letters(char *to, const char *word, int len)
{
    if (len > LONGEST_WORD)
        return 0;
    for (int i = 0; i < len; i++)
        to[i] = IS(word[i], UPPER) ? word[i] + 'a' - 'A' : word[i];
    return len;
}

static const Word *find_conditional(const char *word, int len)
{
    for (unsigned i = 0; i < sizeof conditionals / sizeof *conditionals; i++) {
        int start = strlen(conditionals[i].start);
        if (len <= start || memcmp(word, conditionals[i].start, start) != 0)
            continue;
        const Word *condition = find_word(&condition_list, word + start, len - start);
        if (condition && condition->role & conditionals[i].conditions)
            return &conditionals[i].word;
    }
    return NULL;
}

static const Word *find_operation(const char *name, int len)
{
    static const Word macro_call = {"", SYN_FUNCTION_SPECIAL, OPERANDS};
    char word[LONGEST_WORD];
    len = in_small_letters(word, name, len);
    const Word *found = find_word(&instruction_list, word, len);
    if (!found)
        found = find_word(&directive_list, word, len);
    if (!found)
        found = find_conditional(word, len);
    return found ? found : &macro_call;
}

// ---- Pieces of a line

static const char *line;
static int line_len;
static unsigned char *styles;

static char char_at(int at)
{
    return at < line_len ? line[at] : '\0';
}

static int skip(int at, int kinds)
{
    while (at < line_len && IS(line[at], kinds))
        at++;
    return at;
}

// Paints one character, and gives the place after it.
static int paint_sign(int at, int style)
{
    styles[at] = style;
    return at + 1;
}

// After a backslash comes one letter, or a name as in \<this>.
static int end_of_macro_argument(int at)
{
    if (char_at(at + 1) != '<')
        return at + 2 < line_len ? at + 2 : line_len;
    while (at < line_len && line[at] != '>')
        at++;
    return at < line_len ? at + 1 : at;
}

// A dot is only part of a name at its start, as in .loop. Gives `at` when no
// name starts there.
static int end_of_name(int at)
{
    int from = at;
    if (char_at(at) == '.')
        at++;
    while (at < line_len) {
        if (line[at] == '\\')
            at = end_of_macro_argument(at);
        else if (IS(line[at], LETTER | DIGIT) || (line[at] == '$' && at > from))
            at++;
        else
            break;
    }
    return at;
}

// A label may have more parts, as in main.loop.
static int end_of_label(int at)
{
    int end = end_of_name(at);
    while (end > at && char_at(end) == '.')
        end = end_of_name(end);
    return end;
}

static void paint_name(int from, int to, int style)
{
    paint(styles, from, to, style);
    for (int at = from; at < to; at++)
        if (line[at] == '\\') {
            int end = end_of_macro_argument(at);
            paint(styles, at, end, SYN_PARAMETER);
            at = end - 1;
        }
}

static void paint_rest_as_comment(int at)
{
    paint_comment(styles, line, skip(at, SPACE), line_len);
}

// ---- Operands

static int paint_string(int at)
{
    char quote = line[at];
    styles[at++] = SYN_STRING;
    while (at < line_len && line[at] != quote) {
        bool is_macro_argument = line[at] == '\\' && at + 1 < line_len && line[at + 1] != quote;
        int end = is_macro_argument ? at + 2 : at + 1;
        paint(styles, at, end, is_macro_argument ? SYN_ESCAPE : SYN_STRING);
        at = end;
    }
    return at < line_len ? paint_sign(at, SYN_STRING) : at;
}

static int end_of_decimal(int at)
{
    int end = skip(at, DIGIT);
    if (char_at(end) == '.' && IS(char_at(end + 1), DIGIT))
        end = skip(end + 1, DIGIT);
    int exponent = char_at(end + 1) == '-' || char_at(end + 1) == '+' ? end + 2 : end + 1;
    if ((char_at(end) == 'e' || char_at(end) == 'E') && IS(char_at(exponent), DIGIT))
        end = skip(exponent, DIGIT);
    return end;
}

// Where the number that starts here ends, or `at`.
static int end_of_number(int at)
{
    if (IS(line[at], DIGIT))
        return end_of_decimal(at);
    int from = at + 1, end = from;
    if (line[at] == '$')
        end = skip(from, HEX);
    else if (line[at] == '%')
        while (char_at(end) == '0' || char_at(end) == '1')
            end++;
    else if (line[at] == '@')
        while (char_at(end) >= '0' && char_at(end) <= '7')
            end++;
    return end > from ? end : at;
}

// The .w of d0.w, and not the one of main.word.
static bool is_size(int at)
{
    char size = char_at(at + 1);
    bool follows_operand = at > 0 && (IS(line[at - 1], LETTER | DIGIT) || line[at - 1] == ')' || line[at - 1] == '$');
    return line[at] == '.' && follows_operand && size && strchr("bwlsdxpqBWLSDXPQ", size) && end_of_name(at) == at + 2;
}

static int style_of_name(int from, int to)
{
    char word[LONGEST_WORD];
    const Word *found = find_word(&register_list, word, in_small_letters(word, line + from, to - from));
    if (found)
        return found->style;
    if (line[from] == '.' || line[to - 1] == '$')
        return SYN_LABEL;
    return is_all_capitals(line + from, to - from) ? SYN_CONSTANT : SYN_VARIABLE;
}

static int paint_operand_part(int at, bool is_first)
{
    char c = line[at];
    if (c == '"' || c == '\'')
        return paint_string(at);
    const char *closing = c == '<' && is_first ? memchr(line + at, '>', line_len - at) : NULL;
    if (closing) {
        int end = closing - line + 1;
        paint(styles, at, end, SYN_STRING);
        return end;
    }
    if (is_size(at)) {
        paint(styles, at, at + 2, SYN_TYPE);
        return at + 2;
    }
    int end = end_of_number(at);
    if (end > at && char_at(end) != '$') {
        paint(styles, at, end, SYN_NUMBER);
        return end;
    }
    end = end_of_name(at);
    if (end > at) {
        paint_name(at, end, style_of_name(at, end));
        return end;
    }
    if (strchr("()[]{}", c))
        return paint_sign(at, SYN_BRACKET);
    return paint_sign(at, c == ',' || c == ':' ? SYN_DELIMITER : SYN_OPERATOR);
}

// A blank ends them, but not after a comma. What follows is a comment.
static void paint_operands(int at)
{
    bool is_first = true;
    while (at < line_len && line[at] != ';' && !IS(line[at], SPACE)) {
        int end = paint_operand_part(at, is_first);
        is_first = line[at] == ',';
        at = is_first ? skip(end, SPACE) : end;
    }
    paint_rest_as_comment(at);
}

static int paint_file_name(int at)
{
    int end = at;
    while (end < line_len && !IS(line[end], SPACE) && line[end] != ',' && line[end] != ';')
        end++;
    paint(styles, at, end, SYN_STRING);
    return end;
}

// ---- Lines

// The end of the label that starts at the first thing on the line, or `at` when
// that is no label.
static int end_of_own_label(int at)
{
    int end = end_of_label(at);
    return at == 0 || char_at(end) == ':' ? end : at;
}

static int skip_colons(int at)
{
    while (char_at(at) == ':')
        at = paint_sign(at, SYN_DELIMITER);
    return skip(at, SPACE);
}

static bool is_erem(int at)
{
    char word[LONGEST_WORD];
    int len = in_small_letters(word, line + at, end_of_name(at) - at);
    return len == 4 && memcmp(word, "erem", 4) == 0;
}

static int style_of_label(Role role)
{
    if (role == MACRO)
        return SYN_FUNCTION_SPECIAL;
    return role == GIVES_A_VALUE ? SYN_CONSTANT : SYN_LABEL;
}

// The instruction, directive or macro call at `at`, which ends before *end.
static const Word *operation_at(int at, int *end)
{
    static const Word equals = {"=", SYN_OPERATOR, GIVES_A_VALUE}, nothing = {"", UI_TEXT, OPERANDS};
    if (char_at(at) == '=') {
        *end = char_at(at + 1) == '=' ? at + 2 : at + 1;
        return &equals;
    }
    *end = end_of_name(at);
    return *end > at ? find_operation(line + at, *end - at) : &nothing;
}

void highlight_m68k(LineState *state, const char *text, int len, unsigned char *to)
{
    line = text;
    line_len = len;
    styles = to;
    paint(styles, 0, len, UI_TEXT);
    int label = skip(0, SPACE), label_end = end_of_own_label(label);
    int at = skip_colons(label_end);
    if (state->m68k.in_rem) {
        state->m68k.in_rem = !is_erem(label) && !is_erem(at);
        paint_comment(styles, line, 0, len); // with the blanks before it, as in a /* */ of C
        return;
    }

    int end;
    const Word *operation = operation_at(at, &end);
    paint_name(label, label_end, style_of_label(operation->role));
    if (char_at(at) == '*') {
        paint_rest_as_comment(at);
        return;
    }
    paint_name(at, end, operation->style);
    if (char_at(end) == '.') {
        int size_end = end_of_name(end);
        paint(styles, end, size_end, SYN_TYPE);
        end = size_end;
    }

    at = skip(end, SPACE);
    if (operation->role == MACRO && label_end == label) {
        end = end_of_name(at);
        paint_name(at, end, SYN_FUNCTION_SPECIAL);
        at = end;
    }
    if (operation->role == FILE_NAME && char_at(at) != '"' && char_at(at) != '\'')
        at = paint_file_name(at);
    state->m68k.in_rem = operation->role == REM;
    if (operation->role == NO_OPERANDS || operation->role == REM || operation->role == MACRO)
        paint_rest_as_comment(at);
    else
        paint_operands(at);
}

LineStart m68k_line_start(const M68kState *state)
{
    return (LineStart){.in_code = !state->in_rem};
}
