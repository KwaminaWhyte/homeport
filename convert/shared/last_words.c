/* See last_words.h. */
#include "last_words.h"
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { KEPT = 2000, NAMES = 4, NAME = 80 };
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char lost[KEPT + 1]; /* the end of it */
static size_t lost_size;
static char cause[KEPT + 1]; /* from where a report of a crash begins: what follows may be long, and says less */
static size_t cause_size;
static char names[NAMES][NAME];
static size_t name_count;

static bool begins_a_report(const char *text, size_t size)
{
    static const char *const words[] = {"panic: ", "fatal error: ", "panicked at ", "Exception 0x"}; /* Go, Rust, and Go for Windows' own */
    for (size_t i = 0; i < sizeof words / sizeof *words; ++i) if (memmem(text, size, words[i], strlen(words[i]))) return true;
    return false;
}

static void keep(const char *text, size_t size)
{
    if (cause_size || begins_a_report(text, size)) {
        size_t more = size < KEPT - cause_size ? size : KEPT - cause_size;
        memcpy(cause + cause_size, text, more), cause_size += more;
    }
    if (size > KEPT) text += size - KEPT, size = KEPT;
    if (lost_size + size > KEPT) {
        size_t away = lost_size + size - KEPT;
        memmove(lost, lost + away, lost_size -= away);
    }
    memcpy(lost + lost_size, text, size);
    lost_size += size;
}

void last_words_lost(const void *text, size_t size)
{
    if (!text || !size) return;
    pthread_mutex_lock(&lock);
    keep(text, size);
    pthread_mutex_unlock(&lock);
}

void last_words_lost_wide(const void *text, size_t count)
{
    const char *from = text;
    if (!text) return;
    if (count > KEPT) from += (count - KEPT) * 2, count = KEPT;
    pthread_mutex_lock(&lock);
    for (; count--; from += 2) {
        uint16_t letter;
        memcpy(&letter, from, 2);
        keep(letter < 128 ? (const char[]){(char)letter} : "?", 1);
    }
    pthread_mutex_unlock(&lock);
}

void last_words_missing(const char *name)
{
    pthread_mutex_lock(&lock);
    bool known = false;
    for (size_t i = 0; i < NAMES; ++i) known |= !strncmp(names[i], name, NAME - 1);
    if (!known) snprintf(names[name_count++ % NAMES], NAME, "%s", name);
    pthread_mutex_unlock(&lock);
}

const char *last_words_not_found(void)
{
    static char text[NAMES * (NAME + 2) + 60];
    pthread_mutex_lock(&lock);
    size_t count = name_count < NAMES ? name_count : NAMES, size = 0;
    text[0] = 0;
    for (size_t i = 0; i < count; ++i) /* the last one first */
        size += (size_t)snprintf(text + size, sizeof text - size, "%s%s", i ? ", " : ". It had asked for these, which are not there: ", names[(name_count - 1 - i) % NAMES]);
    pthread_mutex_unlock(&lock);
    return text;
}

void last_words(int code)
{
    static bool told;
    kit_process_says_code((uint32_t)code);
    if (told || !code) return;
    told = true;
    fflush(NULL);
    lost[lost_size] = 0;
    const size_t size = cause_size ? cause_size : lost_size;
    char *text = cause_size ? cause : lost;
    for (size_t i = 0; i < size; ++i) if (!text[i]) text[i] = ' ';
    if (size) kit_tell("converted program wrote this, where nobody reads it:\n%s%s", text, text[size - 1] == '\n' ? "" : "\n");
    kit_tell("converted program ended with exit code %d\n", code);
}
