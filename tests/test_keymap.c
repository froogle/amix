// Every key that Helix has in normal mode does something here too, or is listed
// as left out. The lists are what Helix 25.07 says in its own command palette.
#include <string.h>

#include "commands.h"
#include "harness.h"

static const char *const in_both =
    "h <left> l <right> gk gj k <up> j <down> C <A-C> w b e W B E t f T F <A-.> r ~ <A-`> ` <C-b> z<C-b> "
    "z<pageup> <pageup> Z<C-b> Z<pageup> <pagedown> z<C-f> z<pagedown> <C-f> Z<pagedown> Z<C-f> z<C-u> "
    "z<backspace> Z<backspace> Z<C-u> <C-u> z<C-d> z<space> <C-d> Z<space> Z<C-d> % s S <A-s> <A-minus> "
    "<A-_> / z/ Z/ z? ? Z? zn Zn n N zN ZN <A-*> * <space>/ x X <A-x> d <A-d> c <A-c> ; <A-;> <A-:> i a : "
    "<space>f <space>F <space>e <space>E <space>b <space>j <space>s <space>' I A o O <esc> v [<space> "
    "]<space> gg gf <C-w>f <space>wf <C-w>F <space>wF gt gc gb ga gm g. G ge <home> gh gl <end> g| gn gp "
    "gs _ u U <A-u> <A-U> y <space>y <space>Y R <space>R p P <space>p <space>P <gt> <lt> J <A-J> K <A-K> "
    "& , <A-,> <C-c> <space>c <space><A-c> <space>C ) ( <A-)> <A-(> <tab> <C-i> <C-o> <C-s> <C-w><C-l> "
    "<C-w>l <C-w><right> <space>w<right> <space>wl <space>w<C-l> <C-w><left> <C-w>h <C-w><C-h> <space>wh "
    "<space>w<left> <space>w<C-h> <C-w><up> <C-w>k <C-w><C-k> <space>wk <space>w<up> <space>w<C-k> <C-w>j "
    "<C-w><C-j> <C-w><down> <space>w<down> <space>wj <space>w<C-j> <C-w>L <space>wL <C-w>H <space>wH "
    "<C-w>K <space>wK <C-w>J <space>wJ <C-w>t <C-w><C-t> <space>w<C-t> <space>wt <C-w><C-w> <C-w>w "
    "<space>ww <space>w<C-w> <C-w><C-s> <C-w>s <space>w<C-s> <space>ws <C-w>ns <C-w>n<C-s> <space>wns "
    "<space>wn<C-s> <C-w>v <C-w><C-v> <space>wv <space>w<C-v> <C-w>n<C-v> <C-w>nv <space>wnv "
    "<space>wn<C-v> <C-w>q <C-w><C-q> <space>w<C-q> <space>wq <C-w><C-o> <C-w>o <space>wo <space>w<C-o> \" "
    "zm Zm zt Zt zc zz Zz Zc zb Zb zk z<up> Zk Z<up> z<down> zj Zj Z<down> mm ms mr md ma mi ]f [f ]t [t "
    "]a [a ]c [c ]T [T ]e [e ]p [p | <A-|> ! <A-!> $ <C-a> <C-x> Q q <space>? gw ";

// They need a tree of the program, a language server, git or a debugger. Or, for
// C-z, a shell to go back to.
static const char *const left_out =
    "<A-e> <A-b> <space>a <space>g <space>h <space>S <space>d <space>D gd gD gy gi gr [D ]D ]d [d ]g [g "
    "[G ]G = <space>k <A-o> <A-up> <A-i> <A-down> <A-n> <A-right> <A-p> <A-left> <A-a> <A-I> <S-A-down> "
    "<space>Gl <space>Gr <space>Gb <space>Gc <space>Gh <space>Gi <space>Go <space>Gn <space>Gv <space>Gt "
    "<space>G<C-c> <space>G<C-l> <space>Gst <space>Gsf <space>Ge <space>GE <C-z> <space>r ";

static const Binding *binding_in(const Keymap *map, int key)
{
    for (int i = 0; i < map->count; i++)
        if (map->bindings[i].key == key)
            return &map->bindings[i];
    return NULL;
}

// Whether the keys in keys..end lead to a command.
static bool are_bound(const char *keys, const char *end)
{
    const Keymap *map = &normal_keys;
    const Binding *binding = NULL;
    while (keys < end && map) {
        binding = binding_in(map, key_read(&keys));
        map = binding ? binding->menu : NULL;
    }
    return keys == end && binding && binding->run;
}

static void check_all(const char *list, bool wanted)
{
    for (const char *end; (end = strchr(list, ' ')); list = end + 1) {
        char keys[30] = "";
        strncat(keys, list, end - list);
        if (are_bound(list, end) != wanted && strcmp(keys, "<esc>") != 0)
            check_text(keys, wanted ? "a key that does something" : "a key that does nothing");
    }
    check(*list == '\0');
}

void tests(void)
{
    check_all(in_both, true);
    check_all(left_out, false);
}
