/* Which of the converted DLLs run, who holds them, and in which order they began: the same for both sizes of program. runtime.c and
 * runtime64.c include this and say about their modules: */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

enum { PROCESS_ENDS, PROCESS_BEGINS, THREAD_BEGINS, THREAD_ENDS }; /* the reasons of DllMain */

static size_t module_count(void);
static const uint32_t *module_needs(size_t i, uint32_t *count); /* the DLLs that it imports from */
static void module_made_new(size_t i, bool ran_before);         /* its variables as in its file, and those of each thread */
static bool module_tells(size_t i, uint32_t reason, uint64_t reserved, bool threads_too); /* TLS callbacks and DllMain; what DllMain answers */
static void module_listed(size_t i, bool runs);                 /* it begins, or it is gone: the process block has a list */

enum { MODULE_OFF, MODULE_STARTS, MODULE_RUNS, MODULE_ENDS };
typedef struct ModuleUse {
    uint32_t references;
    uint8_t state;
    bool stays;     /* the program imports from it, or from one that does: FreeLibrary never takes it away */
    bool no_threads; /* DisableThreadLibraryCalls */
    bool ran;
    bool *holds;    /* for each of those it needs, whether it has a reference on it */
} ModuleUse;
static ModuleUse *module_uses;
static uint32_t *module_order; /* those that run, in the order in which their DllMain was called */
static size_t modules_running;
static bool modules_ending;

static ModuleUse *module_use(size_t i)
{
    if (!module_uses) {
        module_uses = calloc(module_count() + 1, sizeof *module_uses);
        module_order = calloc(module_count() + 1, sizeof *module_order);
    }
    return &module_uses[i];
}

static void module_let_go(size_t i);
static void module_drop_needed(size_t i)
{
    uint32_t count;
    const uint32_t *needs = module_needs(i, &count);
    ModuleUse *use = module_use(i);
    for (uint32_t k = count; k--;) {
        if (use->holds && use->holds[k]) use->holds[k] = false, module_let_go(needs[k]);
    }
}

/* Those it needs first, then its own DllMain. The one that asked takes the reference. In a circle of DLLs the one that is being
 * started already is not held, so the circle can go again. */
static bool module_start(size_t i, const char **failed, const char *(*name)(size_t))
{
    ModuleUse *use = module_use(i);
    if (use->state != MODULE_OFF) return true;
    use->state = MODULE_STARTS;
    module_made_new(i, use->ran);
    uint32_t count;
    const uint32_t *needs = module_needs(i, &count);
    if (count && !use->holds) use->holds = calloc(count, sizeof *use->holds);
    bool good = true;
    for (uint32_t k = 0; good && k < count; ++k) {
        good = module_start(needs[k], failed, name);
        if (good && module_use(needs[k])->state == MODULE_RUNS) ++module_use(needs[k])->references, use->holds[k] = true;
    }
    if (good) {
        use->ran = true;
        module_listed(i, true);
        good = module_tells(i, PROCESS_BEGINS, 0, true);
        if (!good) *failed = name(i), module_tells(i, PROCESS_ENDS, 0, true), module_listed(i, false); /* as Windows does at once */
    }
    if (!good) {
        module_drop_needed(i);
        use->state = MODULE_OFF, use->references = 0;
        return false;
    }
    use->state = MODULE_RUNS;
    module_order[modules_running++] = (uint32_t)i;
    return true;
}

static bool module_load(size_t i, const char **failed, const char *(*name)(size_t))
{
    if (!module_start(i, failed, name)) return false;
    if (module_use(i)->state != MODULE_ENDS) ++module_use(i)->references;
    return true;
}

static void module_let_go(size_t i)
{
    ModuleUse *use = module_use(i);
    if (use->stays || modules_ending || !use->references || --use->references || use->state != MODULE_RUNS) return;
    use->state = MODULE_ENDS;
    module_tells(i, PROCESS_ENDS, 0, true);
    size_t at = 0;
    while (at < modules_running && module_order[at] != i) ++at;
    if (at < modules_running) --modules_running;
    for (; at < modules_running; ++at) module_order[at] = module_order[at + 1];
    module_listed(i, false);
    use->state = MODULE_OFF;
    module_drop_needed(i);
}

static void modules_hear_of_thread(bool begins)
{
    if (!module_uses) return;
    for (size_t k = 0; k < modules_running; ++k) {
        const size_t i = module_order[begins ? k : modules_running - 1 - k];
        module_tells(i, begins ? THREAD_BEGINS : THREAD_ENDS, 0, !module_use(i)->no_threads);
    }
}

/* The last one that began goes first. */
static void modules_end(void)
{
    modules_ending = true;
    while (modules_running) {
        const size_t i = module_order[--modules_running];
        module_use(i)->state = MODULE_ENDS;
        module_tells(i, PROCESS_ENDS, 1, true);
        module_use(i)->state = MODULE_OFF;
    }
}
