#include "completion.h"

#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "prompt.h"
#include "settings.h"
#include "theme_files.h"

// Only the best are kept, so that a folder with thousands takes little memory
// and time.
#define MOST_CHOICES 200
#define LONGEST_NAME 110

// From the best to the worst.
typedef enum { IS_ALIAS, STARTS_WITH_IT, HAS_IT, HAS_ITS_LETTERS, NO_MATCH } Match;

typedef struct {
    Match match;
    char name[LONGEST_NAME + 1];
} Choice;

static enum { OFF, WANTED, LOOKING, FOUND } phase;
static Choice *choices;                   // room for MOST_CHOICES
static unsigned char order[MOST_CHOICES]; // of choices, the best first
static int count;
static int chosen = -1; // none
static bool has_failed;         // there was no memory to look
static bool is_for_name;       // of the command, not one of its words
static WordKind kind;
static Buf before;             // the line up to what is being completed
static Buf folder;             // the folder in that word
static Buf typed;              // and what comes after it
static PlatformFolder *reading;

static void stop_reading(void)
{
    if (reading)
        platform_folder_close(reading);
    reading = NULL;
}

void completion_restart(void)
{
    stop_reading();
    phase = WANTED;
    count = 0;
    chosen = -1;
}

void completion_stop(void)
{
    completion_restart();
    phase = OFF;
    mem_free(choices);
    choices = NULL;
    buf_free(&before);
    buf_free(&folder);
    buf_free(&typed);
}

bool completion_is_wanted(void)
{
    return phase == WANTED;
}

bool completion_has_work(void)
{
    return phase == LOOKING;
}

// ---- Which names fit what was typed

static bool same_letter(char a, char b)
{
    return lower_case((unsigned char)a) == lower_case((unsigned char)b);
}

static bool starts_with(const char *name, const char *start)
{
    while (*start && same_letter(*name, *start)) {
        name++;
        start++;
    }
    return !*start;
}

static Match match_of(const char *name)
{
    const char *wanted = buf_string(&typed);
    if (starts_with(name, wanted))
        return STARTS_WITH_IT;
    for (const char *at = name; *at; at++)
        if (starts_with(at, wanted))
            return HAS_IT;
    for (; *name; name++)
        if (same_letter(*name, *wanted) && !*++wanted)
            return HAS_ITS_LETTERS;
    return NO_MATCH;
}

static int compare_names(const char *a, const char *b)
{
    while (*a && same_letter(*a, *b)) {
        a++;
        b++;
    }
    return lower_case((unsigned char)*a) - lower_case((unsigned char)*b);
}

// Commands stay in the order of their lists. All others go by the alphabet.
static int compare_choice(const Choice *choice, Match match, const char *name)
{
    if (choice->match != match)
        return choice->match < match ? -1 : 1;
    return is_for_name ? -1 : compare_names(choice->name, name);
}

static void add_choice(const char *name, Match match)
{
    int low = 0, high = count;
    if (match == NO_MATCH || strlen(name) > LONGEST_NAME)
        return;
    while (low < high) {
        int middle = (low + high) / 2;
        int compared = compare_choice(&choices[order[middle]], match, name);
        if (compared == 0)
            return; // such as a theme of the user's with the name of one of ours
        if (compared < 0)
            low = middle + 1;
        else
            high = middle;
    }
    if (low == MOST_CHOICES)
        return;
    int place = count < MOST_CHOICES ? count++ : order[MOST_CHOICES - 1]; // over the worst
    memmove(order + low + 1, order + low, count - 1 - low);
    order[low] = place;
    choices[place].match = match;
    strcpy(choices[place].name, name);
}

static void add_command(const TypedCommand *command)
{
    char with_force[LONGEST_NAME + 1];
    const char *wanted = buf_string(&typed);
    bool force = typed.len > 0 && wanted[typed.len - 1] == '!';
    bool is_alias = has_alias(command, wanted, typed.len - force);
    add_choice(command->name, is_alias && !force ? IS_ALIAS : match_of(command->name));
    if (!command->force_help)
        return;
    strcpy(with_force, command->name);
    strcat(with_force, "!");
    add_choice(with_force, is_alias && force ? IS_ALIAS : match_of(with_force));
}

// ---- Files

static bool has_ending(const char *name, const char *ending)
{
    long len = strlen(name), ending_len = strlen(ending);
    return len > ending_len && compare_names(name + len - ending_len, ending) == 0;
}

static void add_from_folder(const char *file, bool is_folder)
{
    char name[LONGEST_NAME + 2];
    if (strlen(file) > LONGEST_NAME)
        return;
    strcpy(name, file);
    if (kind == WORDS_THEMES) {
        if (!has_ending(name, ".toml"))
            return;
        name[strlen(name) - strlen(".toml")] = '\0';
    } else if (has_ending(name, ".info")) { // the icon of another file
        return;
    } else if (kind == WORDS_FOLDERS) {
        if (!is_folder)
            return;
    } else if (is_folder) {
        strcat(name, "/");
    }
    add_choice(name, match_of(name));
}

// Take a few from the folder. True once there are no more.
static bool read_some(int most)
{
    for (int i = 0; i < most; i++) {
        bool is_folder;
        const char *name = platform_folder_next(reading, &is_folder);
        if (!name) {
            stop_reading();
            phase = FOUND;
            return true;
        }
        add_from_folder(name, is_folder);
    }
    return false;
}

#define NAMES_AT_ONCE 8

bool completion_work(void)
{
    return read_some(NAMES_AT_ONCE);
}

// ---- Starting to look

static void add_names_of_kind(void)
{
    switch (kind) {
    case WORDS_BUFFERS:
        for (const Document *doc = ed.documents; doc; doc = doc->next)
            add_choice(document_name(doc), match_of(document_name(doc)));
        break;
    case WORDS_THEMES:
        add_choice("default", match_of("default"));
        for (int i = 0; built_in_theme(i); i++)
            add_choice(built_in_theme(i), match_of(built_in_theme(i)));
        break;
    case WORDS_LANGUAGES:
        for (int i = 0; language_at(i); i++)
            add_choice(language_at(i)->name, match_of(language_at(i)->name));
        break;
    case WORDS_SETTINGS:
        for (int i = 0; i < setting_count; i++)
            add_choice(all_settings[i].name, match_of(all_settings[i].name));
        break;
    default:
        break;
    }
}

static WordKind kind_of_word(const TypedCommand *command, int number)
{
    bool is_too_many = !command || (command->most >= 0 && number >= command->most);
    bool is_value = command && command->words == WORDS_SETTINGS && number > 0;
    return is_too_many || is_value ? WORDS_NONE : command->words;
}

// Take the line apart: which word, of what kind, and the folder in it.
static void read_line(void)
{
    const Buf *line = &prompt.line;
    LastWord word;
    long name_len = command_name_length(line->data, line->len);
    buf_clear(&before);
    buf_clear(&folder);
    buf_clear(&typed);
    kind = WORDS_NONE;
    is_for_name = name_len == line->len;
    if (is_for_name) {
        buf_add(&typed, line->data, line->len);
        return;
    }
    last_word_read(&word, line->data, line->len);
    kind = kind_of_word(find_typed_command(line->data, name_len), word.number);
    long folder_len = kind == WORDS_FILES || kind == WORDS_FOLDERS ? word.text.len : 0;
    while (folder_len > 0 && word.text.data[folder_len - 1] != '/' && word.text.data[folder_len - 1] != ':')
        folder_len--;
    buf_add(&before, line->data, word.start);
    buf_add(&folder, word.text.data, folder_len);
    if (word.text.len > folder_len)
        buf_add(&typed, word.text.data + folder_len, word.text.len - folder_len);
    typed.failed |= word.text.failed;
    buf_free(&word.text);
}

bool completion_start(void)
{
    phase = FOUND;
    read_line();
    if (!choices)
        choices = mem_get(MOST_CHOICES * sizeof *choices);
    has_failed = !choices || before.failed || folder.failed || typed.failed;
    if (has_failed)
        return true;
    if (is_for_name)
        for (int i = 0; command_lists[i]; i++)
            for (const TypedCommand *command = command_lists[i]; command->name; command++)
                add_command(command);
    add_names_of_kind();
    if (kind == WORDS_THEMES)
        themes_folder_name(&folder);
    if (kind == WORDS_THEMES || kind == WORDS_FILES || kind == WORDS_FOLDERS)
        reading = platform_folder_open(buf_string(&folder));
    if (kind == WORDS_THEMES)
        buf_clear(&folder); // it is no part of the name
    if (reading)
        phase = LOOKING;
    return !reading;
}

// ---- Choosing

static bool ends_in_slash(const char *name)
{
    return *name && name[strlen(name) - 1] == '/';
}

// The word in quotes if it needs them. A folder gets no quote at its end, so
// that typing can go on. The command does as if there was one.
static void add_quoted(Buf *line, const char *word)
{
    bool needs_quotes = strpbrk(word, " \t%") || strchr("'\"`", *word);
    if (!needs_quotes) {
        buf_add_string(line, word);
        return;
    }
    buf_add_char(line, '\'');
    for (const char *c = word; *c; c++) {
        if (*c == '\'')
            buf_add_char(line, '\'');
        buf_add_char(line, *c);
    }
    if (kind != WORDS_FOLDERS && !ends_in_slash(word))
        buf_add_char(line, '\'');
}

static void show_chosen(void)
{
    Buf line = {0}, word = {0};
    buf_add(&word, folder.data, folder.len);
    buf_add_string(&word, completion_name(chosen));
    buf_add(&line, before.data, before.len);
    if (is_for_name)
        buf_add_string(&line, buf_string(&word));
    else
        add_quoted(&line, buf_string(&word));
    if (word.failed || line.failed)
        show_error("Out of memory");
    else
        prompt_show_line(&line);
    buf_free(&word);
    buf_free(&line);
}

void completion_step(int step)
{
    if (phase == WANTED)
        completion_start();
    while (phase == LOOKING && !platform_escape_is_waiting())
        read_some(1);
    if (has_failed)
        show_error("Out of memory");
    if (phase != FOUND || count == 0)
        return;
    if (chosen < 0 && step < 0)
        chosen = 0;
    chosen = (chosen + step + count) % count;
    show_chosen();
    // The only one: the next Tab is for what is in it.
    if (count == 1 && ends_in_slash(completion_name(0)))
        completion_restart();
}

bool completion_enters_folder(void)
{
    if (chosen < 0 || !ends_in_slash(completion_name(chosen)))
        return false;
    completion_restart();
    return true;
}

// ---- For drawing

const char *completion_name(int number)
{
    return choices[order[number]].name;
}

bool completion_shown(Completion *shown)
{
    const Buf *line = &prompt.line;
    long len = command_name_length(line->data, line->len);
    if (phase != FOUND)
        return false;
    *shown = (Completion){count, chosen, find_typed_command(line->data, len), len > 0 && line->data[len - 1] == '!'};
    return count > 0 || shown->command;
}
