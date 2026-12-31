#include "walk.h"

#include <string.h>

#include "matching.h"

#define NAMES_AT_ONCE 8

// ---- One folder

bool listing_open(Listing *listing, const char *folder, bool folders_first)
{
    listing_free(listing);
    listing->folders_first = folders_first;
    listing->reading = platform_folder_open(folder);
    return listing->reading != NULL;
}

static void stop_reading(Listing *listing)
{
    if (listing->reading)
        platform_folder_close(listing->reading);
    listing->reading = NULL;
}

void listing_free(Listing *listing)
{
    stop_reading(listing);
    buf_free(&listing->names);
    buf_free(&listing->order);
}

long listing_count(const Listing *listing)
{
    return listing->order.len / (long)sizeof(long);
}

bool listing_failed(const Listing *listing)
{
    return listing->names.failed || listing->order.failed;
}

static const char *entry_at(const Listing *listing, long number)
{
    return listing->names.data + ((const long *)listing->order.data)[number];
}

static bool is_folder_letter(const Listing *listing, char letter)
{
    return (letter == 'a') == listing->folders_first;
}

const char *listing_name(const Listing *listing, long number, bool *is_folder)
{
    const char *entry = entry_at(listing, number);
    *is_folder = is_folder_letter(listing, entry[0]);
    return entry + 1;
}

// How many of them come before this one.
static long place_for(const Listing *listing, const char *entry)
{
    long low = 0, high = listing_count(listing);
    while (low < high) {
        long middle = (low + high) / 2;
        if (compare_names(entry_at(listing, middle), entry) < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static void add_entry(Listing *listing, const char *name, bool is_folder)
{
    long start = listing->names.len;
    if (!buf_reserve(&listing->order, sizeof start))
        return;
    buf_add_char(&listing->names, is_folder == listing->folders_first ? 'a' : 'b');
    buf_add(&listing->names, name, strlen(name) + 1);
    if (listing->names.failed)
        return;
    long place = place_for(listing, listing->names.data + start), count = listing_count(listing);
    long *order = (long *)listing->order.data;
    memmove(order + place + 1, order + place, (count - place) * sizeof *order);
    order[place] = start;
    listing->order.len += sizeof start;
}

bool listing_read(Listing *listing)
{
    for (int i = 0; i < NAMES_AT_ONCE && listing->reading; i++) {
        bool is_folder;
        const char *name = platform_folder_next(listing->reading, &is_folder);
        if (name && !has_ending(name, ".info"))
            add_entry(listing, name, is_folder);
        if (!name || listing_failed(listing))
            stop_reading(listing);
    }
    return !listing->reading;
}

// ---- And those in it

void walk_begin(Walk *walk, const char *base)
{
    *walk = (Walk){.base = base};
    buf_add_char(&walk->waiting, '\0'); // the first is the base itself
}

void walk_free(Walk *walk)
{
    listing_free(&walk->listing);
    buf_free(&walk->folder);
    buf_free(&walk->waiting);
    buf_free(&walk->seen);
}

static bool is_wanted(const char *name)
{
    static const char *const packed[] = {".lha", ".lzh", ".lzx", ".zip", ".gz", ".bz2", ".xz", ".tgz", ".7z", ".adf", ".adz", ".dms", ".hdf", ".iso"};
    for (unsigned i = 0; i < sizeof packed / sizeof *packed; i++)
        if (has_ending(name, packed[i]))
            return false;
    return name[0] != '.';
}

static bool was_seen(const Buf *seen, const Buf *name)
{
    long len;
    for (long at = 0; at < seen->len; at += sizeof len + len) {
        memcpy(&len, seen->data + at, sizeof len);
        if (len == name->len && memcmp(seen->data + at + sizeof len, name->data, len) == 0)
            return true;
    }
    return false;
}

// False for a folder that was gone through already, by a link to it.
static bool is_new_folder(Walk *walk, const char *path)
{
    Buf full = {0};
    platform_ask_for_disks(false);
    bool is_known = *path ? platform_full_name(path, &full) : platform_current_folder(&full);
    bool is_new = is_known && !was_seen(&walk->seen, &full);
    platform_ask_for_disks(true);
    walk->seen_before = walk->seen.len;
    if (is_new) {
        buf_add(&walk->seen, &full.len, sizeof full.len);
        buf_add(&walk->seen, full.data, full.len);
    }
    buf_free(&full);
    return is_new;
}

static void open_next_folder(Walk *walk)
{
    Buf path = {0};
    long start = walk->waiting.len - 1;
    while (start > 0 && walk->waiting.data[start - 1])
        start--;
    buf_clear(&walk->folder);
    buf_add_string(&walk->folder, walk->waiting.data + start);
    walk->waiting.len = start;
    walk->given = 0;
    buf_add_string(&path, walk->base);
    buf_add_string(&path, buf_string(&walk->folder));
    if (is_new_folder(walk, buf_string(&path)) && !path.failed)
        listing_open(&walk->listing, buf_string(&path), false);
    walk->failed |= path.failed || walk->folder.failed || walk->seen.failed;
    buf_free(&path);
}

static void add_waiting(Walk *walk, const char *name)
{
    buf_add_string(&walk->waiting, buf_string(&walk->folder));
    buf_add_string(&walk->waiting, name);
    buf_add(&walk->waiting, "/", 2);
}

// From here on in the listing there are only folders.
static void leave_folder(Walk *walk)
{
    bool is_folder;
    for (long i = listing_count(&walk->listing) - 1; i >= walk->given; i--) {
        const char *name = listing_name(&walk->listing, i, &is_folder);
        if (name[0] != '.')
            add_waiting(walk, name);
    }
    walk->failed |= walk->waiting.failed;
    listing_free(&walk->listing);
    walk->given = 0;
}

WalkState walk_next(Walk *walk, Buf *name)
{
    bool is_folder = false;
    walk->failed |= listing_failed(&walk->listing) || walk->waiting.failed;
    if (walk->failed)
        return WALK_ENDED;
    if (walk->listing.reading) {
        listing_read(&walk->listing);
        return WALK_GOING_ON;
    }
    if (walk->given == listing_count(&walk->listing) && walk->waiting.len == 0)
        return WALK_ENDED;
    if (walk->given == listing_count(&walk->listing)) {
        listing_free(&walk->listing);
        open_next_folder(walk);
        return WALK_GOING_ON;
    }
    const char *file = listing_name(&walk->listing, walk->given, &is_folder);
    if (is_folder) {
        leave_folder(walk);
        return WALK_GOING_ON;
    }
    walk->given++;
    if (!is_wanted(file))
        return WALK_GOING_ON;
    buf_clear(name);
    buf_add_string(name, buf_string(&walk->folder));
    buf_add_string(name, file);
    buf_string(name);
    walk->failed |= name->failed;
    return name->failed ? WALK_ENDED : WALK_FOUND;
}

void walk_pause(Walk *walk)
{
    if (!walk->listing.reading)
        return;
    // It is read from the start when the walk goes on.
    listing_free(&walk->listing);
    walk->seen.len = walk->seen_before;
    buf_add_string(&walk->waiting, buf_string(&walk->folder));
    buf_add_char(&walk->waiting, '\0');
}
