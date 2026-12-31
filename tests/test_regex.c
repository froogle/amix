// Regular expressions.
#include <string.h>

#include "harness.h"
#include "memory.h"
#include "regex.h"

// The text with [ ] around every match, or what is wrong with the pattern.
static const char *matches(const char *pattern, const char *string, bool ignore_case, long budget)
{
    static Buf shown;
    Text text;
    const char *problem;
    buf_clear(&shown);
    Regex *regex = regex_new(pattern, strlen(pattern), ignore_case, &problem);
    if (!regex)
        return problem;
    text_init(&text, string, strlen(string));
    // The gap in the middle, where it can get in the way.
    text_reserve(&text, 10, 1);
    text_replace(&text, text_len(&text) / 2, 0, "", 0);
    RegexSearch search;
    regex_search_init(&search, regex, &text, 0, text_len(&text));
    long done = 0;
    SearchState state;
    do {
        long left = budget;
        state = regex_search_next(&search, &left);
        if (state != SEARCH_FOUND)
            continue;
        for (; done < search.start; done++)
            buf_add_char(&shown, text_at(&text, done));
        buf_add_char(&shown, '[');
        for (; done < search.end; done++)
            buf_add_char(&shown, text_at(&text, done));
        buf_add_char(&shown, ']');
    } while (state != SEARCH_ENDED);
    for (; done < text_len(&text); done++)
        buf_add_char(&shown, text_at(&text, done));
    text_free(&text);
    regex_free(regex);
    return buf_string(&shown);
}

static void check_both(const char *pattern, const char *text, bool ignore_case, const char *want, int line)
{
    check_same(matches(pattern, text, ignore_case, 1000000), want, __FILE__, line);
    check_same(matches(pattern, text, ignore_case, 1), want, __FILE__, line);
}
#define check_matches(pattern, text, want) check_both(pattern, text, false, want, __LINE__)
#define check_any_case(pattern, text, want) check_both(pattern, text, true, want, __LINE__)
#define check_problem(pattern, want) check_text(matches(pattern, "", false, 1000), want)

static void characters(void)
{
    check_matches("ab", "ab aab b", "[ab] a[ab] b");
    check_matches("aab", "aaab", "a[aab]");
    check_matches("a.c", "abc a\nc a.c", "[abc] a\nc [a.c]");
    check_matches("a\\.c\\\\", "abc a.c\\", "abc [a.c\\]");
    check_matches("\\x41\\x{42}\\u0043\\t", "ABC\t", "[ABC\t]");
    check_matches("\xe9", "\xe8\xe9", "\xe8[\xe9]");
    check_matches("}]", "a}]", "a[}]]");
    check_matches("abc", "ab", "ab");
}

static void sets(void)
{
    check_matches("[a-c]", "abcd-", "[a][b][c]d-");
    check_matches("[^a-c]", "abcd-", "abc[d][-]");
    check_matches("[]a-]", "]ab-", "[]][a]b[-]");
    check_matches("[\\]\\d]", "]a1", "[]]a[1]");
    check_matches("[[:alpha:]_]+", "ab_1c", "[ab_]1[c]");
    check_matches("[[:^digit:]]", "1a2", "1[a]2");
    check_matches("\\w+", "caf\xe9 a_1-b", "[caf\xe9] [a_1]-[b]");
    check_matches("\\W+\\S", "a -b", "a[ -b]");
    check_matches("\\d\\D\\s", "1a 11 ", "[1a ]11 ");
}

static void ignoring_case(void)
{
    check_any_case("ab", "AB aB", "[AB] [aB]");
    check_any_case("[a-c]x", "Bx CX", "[Bx] [CX]");
    check_any_case("[^a]", "Ab", "A[b]");
    check_any_case("\xe9\xd7", "\xc9\xd7\xc9\xf7", "[\xc9\xd7]\xc9\xf7");
    check_matches("(?i)a(?-i)b", "Ab AB", "[Ab] AB");
    check_matches("(?i:a)b", "Ab aB", "[Ab] aB");
    check_matches("((?i)a)b", "Ab aB", "[Ab] aB");
}

static void repeating(void)
{
    check_matches("ab*", "a abb b", "[a] [abb] b");
    check_matches("ab+", "a abb b", "a [abb] b");
    check_matches("ab?", "a abb b", "[a] [ab]b b");
    check_matches("a{2}", "a aa aaa", "a [aa] [aa]a");
    check_matches("a{2,}", "a aa aaaa", "a [aa] [aaaa]");
    check_matches("a{1,2}b", "aaab b", "a[aab] b");
    check_matches("ba{0}c", "bac bc", "bac [bc]");
    check_matches("(ab){2}", "ababab", "[abab]ab");
    check_matches("<.*>", "<a><b>", "[<a><b>]");
    check_matches("<.*?>", "<a><b>", "[<a>][<b>]");
    check_matches("a+?", "aa", "[a][a]");
    check_matches("a{1,3}?b", "aab", "[aab]");
    check_matches("a{2,}?", "aaaaa", "[aa][aa]a");
    check_matches("(a*)*b", "aab", "[aab]");
    check_matches("(a*)+", "b", "[]b[]");
}

static void choices(void)
{
    check_matches("a|ab", "ab", "[a]b");
    check_matches("ab|a", "ab", "[ab]");
    check_matches("cat|dog|bird", "dog bird cat", "[dog] [bird] [cat]");
    check_matches("a(b|c|)d", "abd acd ad", "[abd] [acd] [ad]");
    check_matches("(?:a|b)+", "abba c", "[abba] c");
    check_matches("(?P<x>a)(?<y>b)", "ab", "[ab]");
    // The longer one started later, so it loses.
    check_matches("bcd|ab", "abcd", "[ab]cd");
}

static void nothing_at_all(void)
{
    check_matches("", "ab", "[]a[]b[]");
    check_matches("x*", "axb", "[]a[x]b[]");
    check_matches("a|", "ba", "[]b[a]");
    check_matches("a", "", "");
}

static void places(void)
{
    check_matches("^a", "aa\na", "[a]a\n[a]");
    check_matches("a$", "aa\na", "a[a]\n[a]");
    check_matches("^$", "a\n\nb\n", "a\n[]\nb\n[]");
    check_matches("\\Aa|b\\z", "a\nab b\nb", "[a]\nab b\n[b]");
    check_matches("(?-m)^a$", "a\na", "a\na");
    check_matches("\\bab\\b", "ab abc cab (ab)", "[ab] abc cab ([ab])");
    check_matches("a\\B", "ab a", "[a]b a");
    check_matches("\\<a|b\\>", "ab ba bb", "[a][b] ba b[b]");
}

static void line_breaks(void)
{
    check_matches("a\nb", "a\nb", "[a\nb]");
    check_matches("(?s)a.b", "a\nb", "[a\nb]");
    check_matches("a$", "a\r\nba\r\n", "[a]\r\nb[a]\r\n");
    check_matches(".+", "ab\r\nc", "[ab]\r\n[c]");
    check_matches("\\n", "a\r\nb\n", "a[\r\n]b[\n]");
    check_matches("[^a]", "a\r\nb", "a[\r\n][b]");
    check_matches("^", "a\r\nb", "[]a\r\n[]b");
    check_matches("x*", "ab\r\ncd", "[]a[]b[][\r\n][]c[]d[]");
}

static void which_match_and_where_flags_end(void)
{
    // Once one is found, none that starts later counts.
    check_matches("a(?:bcx)?|c", "abcd", "[a]b[c]d");
    check_matches("(?U)a+", "aaa", "[a][a][a]");
    check_matches("(?U:a+)a+", "aaaa", "[aaaa]");
    check_matches("(?s:a.)b.", "a\nb\naxbx", "a\nb\n[axbx]");
    check_matches("(?-m:^a)|^b", "a\na\nb", "[a]\na\n[b]");
}

static void bad_patterns(void)
{
    check_problem("a(b", "a ) is missing");
    check_problem("a)b", "there is a ) without a (");
    check_problem("[ab", "a ] is missing");
    check_problem("[b-a]", "a range inside [] is the wrong way round");
    check_problem("*a", "there is nothing to repeat");
    check_problem("(?i)*", "there is nothing to repeat");
    check_problem("a|+", "there is nothing to repeat");
    check_problem("a{2,1}", "the numbers inside {} are wrong");
    check_problem("a{x", "the numbers inside {} are wrong");
    check_problem("a\\", "nothing follows the \\");
    check_problem("\\y", "amix doesn't know what a letter after \\ means");
    check_problem("\\x{263a}", "there is no such character on the Amiga");
    check_problem("\\xg", "a character's number is wrong");
    check_problem("(?=a)", "amix doesn't know what follows (?");
    check_problem("(a{1000}){1000}", "it is too big");
    check_problem("((((a{99}){99}){99}){99}){99}", "it is too big");
    check_problem("a{99999999999}", "it is too big");
    char deep[200];
    memset(deep, '(', 100);
    memset(deep + 100, ')', 99);
    deep[199] = '\0';
    check_problem(deep, "too many ( inside each other");
}

// Something other engines need forever for.
static void slow_patterns(void)
{
    char many[201];
    memset(many, 'a', 200);
    many[200] = '\0';
    check_text(matches("(a*)*(a|aa)*b", many, false, 100000000), many);
}

static void only_part_of_a_text(void)
{
    Text text;
    const char *problem;
    long budget = 1000;
    text_init(&text, "xab aby", 7);
    Regex *regex = regex_new("\\bab?|b\\b", 9, false, &problem);
    RegexSearch search;
    regex_search_init(&search, regex, &text, 1, 5);
    // What is around the part counts, but the match stays inside it.
    check(regex_search_next(&search, &budget) == SEARCH_FOUND && search.start == 2 && search.end == 3);
    check(regex_search_next(&search, &budget) == SEARCH_FOUND && search.start == 4 && search.end == 5);
    check(regex_search_next(&search, &budget) == SEARCH_ENDED);
    check(regex_search_next(&search, &budget) == SEARCH_ENDED);
    regex_free(regex);
    text_free(&text);
}

static void crossing_lines(void)
{
    static const struct {
        const char *pattern;
        bool crosses;
    } cases[] = {{"a.b$", false}, {"a\nb", true}, {"\\s", true}, {"[^a]", true}, {"(?s).", true}, {"\\w", false}};
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        const char *problem;
        Regex *regex = regex_new(cases[i].pattern, strlen(cases[i].pattern), false, &problem);
        check(regex_crosses_lines(regex) == cases[i].crosses);
        regex_free(regex);
    }
}

static void no_memory(void)
{
    const char *problem = "";
    Regex *regex = NULL;
    for (long n = 1; !regex; n++) {
        mem_fail_at = n;
        regex = regex_new("(a|[bc]){3}\\d*", 14, false, &problem);
        check(regex || strcmp(problem, "out of memory") == 0);
    }
    mem_fail_at = 0;
    regex_free(regex);
}

void tests(void)
{
    characters();
    sets();
    ignoring_case();
    repeating();
    choices();
    nothing_at_all();
    places();
    line_breaks();
    which_match_and_where_flags_end();
    bad_patterns();
    slow_patterns();
    only_part_of_a_text();
    crossing_lines();
    no_memory();
}
