// Threads of the program that are threads of the Mac too, still one at a time. turns.h includes this.
//
// A program's threads are stacks on one thread of the Mac as a rule. That will not do when a runtime of the Mac's own is in the
// process, as Mono is for a Unity game: it keeps its locks, its calls and its view of the stack per thread of the Mac, and it has
// threads of its own that call the program. So here each thread gets one of the Mac's. `current` has the turn, and only it runs
// the program's code, the kit's, or anything that the scheduler keeps. The others sleep in take_turn or hand_over.
//
// While a thread is inside that runtime it is AWAY. It keeps its turn, so that going there and back costs nothing, but anyone may
// take it: a thread that comes back, and a guard for when it stays away long, as it may be waiting for one of the others.

static bool own_threads; // decided before the program starts
static bool turns_held;  // the other threads may be stopped in a way that this file knows nothing of
static pthread_mutex_t turn_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t somebody_asks = PTHREAD_COND_INITIALIZER;
static std::atomic<int> asking; // threads that came back, or came from outside, and wait for the turn
static auto &arrived = *new std::vector<Thread *>, &left = *new std::vector<Thread *>; // threads of others: their first call into the program, and
// their end, which may come after that of these if they had one
static uint32_t next_thread_id = 0x200;

// The program's stacks and registers, for a garbage collector that has stopped every other thread: nothing here takes a lock.
struct StackPlace { std::atomic<Machine *> cpu; Word bottom, top; };
static StackPlace stack_places[1024];
static void stack_known(Machine *c, Word bottom, Word top)
{
    for (StackPlace &place : stack_places) {
        if (Machine *none = nullptr; place.cpu || !place.cpu.compare_exchange_strong(none, reinterpret_cast<Machine *>(1))) continue;
        place.bottom = bottom, place.top = top, place.cpu = c;
        return;
    }
}
static void stack_forgotten(const Machine *c)
{
    for (StackPlace &place : stack_places) if (place.cpu == c) place.cpu = nullptr;
}

static void free_foreign(Thread *t); // the registers of a thread that was not ours to begin with
static struct Mine {
    Thread *t = nullptr;
    ~Mine()
    {
        if (!t || !t->foreign) return;
        pthread_mutex_lock(&turn_lock);
        left.push_back(t);
        pthread_mutex_unlock(&turn_lock);
    }
} thread_local mine;

static void sleep_for(pthread_cond_t *until, long microseconds)
{
    const timespec moment = {0, microseconds * 1000};
    pthread_cond_timedwait_relative_np(until, &turn_lock, &moment);
}

// With the lock, by the one that has the turn or took it: `t` goes on.
static void give_turn(Thread *t)
{
    current = t;
    wait_running(t->place);
    t->turn = true;
    pthread_cond_signal(&t->called);
}
static void wait_for_turn(Thread *t)
{
    while (!t->turn) pthread_cond_wait(&t->called, &turn_lock);
    t->turn = false;
}

static void hand_over(Thread *before, Thread *next)
{
    const bool ends = before->finished;
    pthread_mutex_lock(&turn_lock);
    give_turn(next);
    if (ends) mine.t = nullptr, before->gone = true; // the next one takes it away as soon as the lock is free
    else wait_for_turn(before);
    pthread_mutex_unlock(&turn_lock);
    if (ends) pthread_exit(nullptr);
}

// With the lock, by a thread that gives the turn up for good: to one that asks, or to one that then looks who can run.
static void turn_to_anyone(const Thread *from)
{
    Thread *away = nullptr, *parked = nullptr;
    for (Thread *t : arrived) if (t->asks) return give_turn(t);
    for (Thread *t : threads) {
        if (t == from || t->finished) continue;
        if (t->where != Thread::LOST) parked = t;
        else if (t->asks) return give_turn(t);
        else away = t;
    }
    if (parked) return parked->looks = true, give_turn(parked);
    if (away) current = away, away->where = Thread::AWAY; // it may keep the turn again until somebody asks
}

// Before a call that leaves the program's world, and after it.
static void go_away()
{
    Thread *t = mine.t;
    if (t->foreign) { // it may never come again
        pthread_mutex_lock(&turn_lock);
        t->where = Thread::LOST;
        turn_to_anyone(t);
        pthread_mutex_unlock(&turn_lock);
        return;
    }
    ++t->journeys;
    t->where = Thread::AWAY;
    if (!asking) return;
    pthread_mutex_lock(&turn_lock);
    if (int away = Thread::AWAY; asking && t->where.compare_exchange_strong(away, Thread::LOST)) turn_to_anyone(t);
    pthread_mutex_unlock(&turn_lock);
}
static void take_turn(Thread *t)
{
    int away = Thread::AWAY;
    if (current == t && t->where.compare_exchange_strong(away, Thread::HERE)) return;
    if (away == Thread::HERE) return; // an exception took it past the end of a call into the program: it has the turn still
    pthread_mutex_lock(&turn_lock);
    t->asks = true, ++asking;
    while (!t->turn) {
        away = Thread::AWAY;
        if (current->where.compare_exchange_strong(away, Thread::LOST)) {
            current = t, t->turn = true;
            wait_running(t->place);
            break;
        }
        pthread_cond_signal(&somebody_asks);
        sleep_for(&t->called, 2000);
    }
    t->turn = false, t->asks = false, --asking;
    t->where = Thread::HERE;
    pthread_mutex_unlock(&turn_lock);
}

// Takes the turn from a thread that stays away, when others are there to have it.
static void *guard_turns(void *)
{
    pthread_setname_np("kit turns");
    const Thread *seen = nullptr;
    for (uint64_t journey = 0;;) {
        usleep(2000);
        pthread_mutex_lock(&turn_lock);
        Thread *t = current;
        const uint64_t now = t->journeys;
        int away = Thread::AWAY;
        if (t->where == Thread::AWAY && seen == t && journey == now && threads.size() > 1 && t->where.compare_exchange_strong(away, Thread::LOST)) turn_to_anyone(t);
        seen = t, journey = now;
        pthread_mutex_unlock(&turn_lock);
    }
}

// By the one that has the turn: threads of others that came or ended since.
static void settle_foreign()
{
    if (!own_threads) return;
    pthread_mutex_lock(&turn_lock);
    for (Thread *t : std::exchange(arrived, {})) threads.push_back(t);
    const std::vector<Thread *> ended = std::exchange(left, {});
    pthread_mutex_unlock(&turn_lock);
    for (Thread *t : ended) free_foreign(t);
}

// The kit's thread for one of somebody else's that calls the program. Its stack is made when it has the turn.
static Thread *foreign_thread()
{
    auto t = new Thread;
    t->fiber = new Fiber;
    t->foreign = true;
    t->where = Thread::LOST;
    pthread_mutex_lock(&turn_lock);
    t->id = next_thread_id += 4;
    t->place = wait_place_for(t->id, false);
    arrived.push_back(t);
    pthread_mutex_unlock(&turn_lock);
    return mine.t = t;
}

static void *thread_of_the_mac(void *it)
{
    auto t = mine.t = static_cast<Thread *>(it);
    pthread_mutex_lock(&turn_lock);
    wait_for_turn(t);
    pthread_mutex_unlock(&turn_lock);
    if (std::exchange(t->looks, false) && !can_run(t)) schedule();
    t->begins();
    return nullptr;
}
static void start_mac_thread(Thread *t, void (*begins)())
{
    t->begins = begins;
    pthread_attr_t like;
    pthread_attr_init(&like);
    pthread_attr_setstacksize(&like, HOST_STACK);
    pthread_attr_setdetachstate(&like, PTHREAD_CREATE_DETACHED);
    pthread_t thread;
    if (pthread_create(&thread, &like, thread_of_the_mac, t)) guest_stop("no room for another thread");
    pthread_attr_destroy(&like);
}
static void use_own_threads()
{
    own_threads = true;
    mine.t = &main_thread;
    pthread_t guard;
    if (!pthread_create(&guard, nullptr, guard_turns, nullptr)) pthread_detach(guard);
}
