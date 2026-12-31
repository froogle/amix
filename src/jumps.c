#include "jumps.h"

#include <string.h>

#include "editor.h"
#include "splits.h"

static bool is_here(const Jump *jump)
{
    return jump->doc == ed.view->doc && selection_is_same(&jump->selection, &ed.view->selection);
}

static void remove_place(JumpList *list, int i)
{
    jump_free(list->places[i]);
    list->count--;
    memmove(list->places + i, list->places + i + 1, (list->count - i) * sizeof *list->places);
    if (list->at > i)
        list->at--;
}

void jumps_clear(JumpList *list)
{
    while (list->count > 0)
        remove_place(list, list->count - 1);
}

bool jumps_copy(JumpList *to, const JumpList *from)
{
    for (int i = 0; i < from->count; i++) {
        Jump *copy = jump_new(from->places[i]->doc, &from->places[i]->selection);
        if (!copy) {
            jumps_clear(to);
            return false;
        }
        to->places[to->count++] = copy;
    }
    to->at = from->at;
    return true;
}

void jumps_forget(JumpList *list, const Document *doc)
{
    for (int i = list->count - 1; i >= 0; i--)
        if (list->places[i]->doc == doc)
            remove_place(list, i);
}

void save_jump_from(const Selection *selection)
{
    JumpList *list = &ed.view->split->jumps;
    Document *doc = ed.view->doc;
    while (list->count > list->at)
        remove_place(list, list->count - 1);
    if (list->count > 0 && list->places[list->count - 1]->doc == doc && selection_is_same(&list->places[list->count - 1]->selection, selection))
        return;
    Jump *jump = jump_new(doc, selection);
    if (!jump) {
        show_error("Out of memory");
        return;
    }
    if (list->count == MAX_JUMPS)
        remove_place(list, 0);
    list->places[list->count++] = jump;
    list->at = list->count;
}

void save_jump(void)
{
    save_jump_from(&ed.view->selection);
}

const Jump *jump_before(long steps)
{
    JumpList *list = &ed.view->split->jumps;
    if (steps > list->at)
        return NULL;
    int back = list->at - steps;
    if (list->at == list->count) {
        // Keep the place we leave, so that we can come back to it.
        const Jump *oldest = list->places[0];
        save_jump();
        bool pushed_out = list->places[0] != oldest;
        if (pushed_out && --back < 0)
            return NULL;
    }
    list->at = back;
    if (is_here(list->places[back])) {
        if (back == 0)
            return NULL;
        list->at--;
    }
    return list->places[list->at];
}

const Jump *jump_after(long steps)
{
    JumpList *list = &ed.view->split->jumps;
    if (steps >= list->count - list->at)
        return NULL;
    list->at += steps;
    return list->places[list->at];
}
