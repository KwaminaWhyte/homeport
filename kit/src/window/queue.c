/* Posted messages: a queue for each thread, as on Windows, so that a thread which never looks at its own keeps nothing from the others. */
#include "raw_input.h"
#include "window.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { MOST = 10000, FIRST_ROOM = 64 }; /* Windows' own limit */
typedef struct Queue { struct Queue *next; DWORD thread; MSG *ring; unsigned start, count, room; } Queue;
static Queue *queues;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static MSG *at(const Queue *queue, unsigned place) { return &queue->ring[(queue->start + place) % queue->room]; }
static Queue *queue_of(DWORD thread, bool make)
{
    Queue *queue = queues;
    while (queue && queue->thread != thread) queue = queue->next;
    if (queue || !make || !(queue = calloc(1, sizeof *queue))) return queue;
    queue->thread = thread, queue->next = queues;
    return queues = queue;
}
static bool grow(Queue *queue)
{
    const unsigned room = queue->room ? queue->room * 2 : FIRST_ROOM;
    MSG *ring = malloc(room * sizeof *ring);
    if (!ring) return false;
    for (unsigned i = 0; i < queue->count; ++i) ring[i] = *at(queue, i);
    free(queue->ring);
    queue->ring = ring, queue->room = room, queue->start = 0;
    return true;
}
/* What came before it moves up: that is seldom more than a few. */
static void take_out(Queue *queue, unsigned place)
{
    for (; place; --place) *at(queue, place) = *at(queue, place - 1);
    queue->start = (queue->start + 1) % queue->room, --queue->count;
}

static bool put(Queue *queue, const MSG *message)
{
    MSG *last = queue->count ? at(queue, queue->count - 1) : NULL;
    /* Windows keeps one WM_MOUSEMOVE, however far the mouse has gone. */
    if (message->message == WM_MOUSEMOVE && last && last->message == WM_MOUSEMOVE && last->hwnd == message->hwnd) {
        last->wParam = message->wParam, last->lParam = message->lParam;
        return true;
    }
    if (queue->count == MOST || (queue->count == queue->room && !grow(queue))) return false;
    *at(queue, queue->count++) = *message;
    return true;
}
bool kit_queue_post(DWORD thread, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    const MSG posted = {.hwnd = hwnd, .message = message, .wParam = wparam, .lParam = lparam, .time = GetTickCount(), .pt = kit_cursor_place()};
    pthread_mutex_lock(&lock);
    Queue *queue = thread ? queue_of(thread, true) : NULL;
    const bool there = queue && put(queue, &posted);
    pthread_mutex_unlock(&lock);
    if (!there && thread) SetLastError(ERROR_NOT_ENOUGH_QUOTA);
    return there;
}

bool kit_queue_take(MSG *message, HWND hwnd, UINT first, UINT last, bool remove)
{
    bool found = false;
    pthread_mutex_lock(&lock);
    Queue *queue = queue_of(GetCurrentThreadId(), false);
    for (unsigned i = 0; queue && i < queue->count && !found; ++i) {
        if (!kit_message_wanted(at(queue, i), hwnd, first, last)) continue;
        *message = *at(queue, i), found = true;
        if (remove) take_out(queue, i);
    }
    pthread_mutex_unlock(&lock);
    if (found && remove && message->message == WM_INPUT) kit_raw_taken(message->lParam);
    return found;
}

void kit_queue_forget_window(HWND hwnd)
{
    pthread_mutex_lock(&lock);
    for (Queue *queue = queues; queue; queue = queue->next) {
        for (unsigned i = 0; i < queue->count;) {
            if (at(queue, i)->hwnd == hwnd) take_out(queue, i);
            else ++i;
        }
    }
    pthread_mutex_unlock(&lock);
}
void kit_queue_forget_thread(DWORD thread)
{
    pthread_mutex_lock(&lock);
    for (Queue **from = &queues; *from; from = &(*from)->next) {
        Queue *queue = *from;
        if (queue->thread != thread) continue;
        *from = queue->next;
        free(queue->ring), free(queue);
        break;
    }
    pthread_mutex_unlock(&lock);
}
