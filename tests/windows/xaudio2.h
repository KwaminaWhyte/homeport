// XAudio2 as a Windows program uses it, for the 32-bit and the 64-bit test: an effect of the program's own at the mastering
// voice looks at the samples, and the program's callbacks tell what happens. Include it after report.h.
#pragma once

struct Id { u32 a; unsigned short b, c; unsigned char d[8]; };
static bool operator==(const Id &a, const Id &b)
{
    for (int i = 0; i < 4; ++i) if (((const u32 *)&a)[i] != ((const u32 *)&b)[i]) return false;
    return true;
}
static const Id ENGINE_IID = {0x8bcf1f58, 0x9fe7, 0x4583, {0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb}}; // 2.0 to 2.7
static const Id ENGINE_20 = {0xfac23f48, 0x31f5, 0x45a8, {0xb4, 0x9b, 0x52, 0x25, 0xd6, 0x14, 0x01, 0xaa}};
static const Id ENGINE_23 = {0x4c5e637a, 0x16c7, 0x4de3, {0x9c, 0x46, 0x5e, 0xd2, 0x21, 0x81, 0x96, 0x2d}};
static const Id ENGINE_27 = {0x5a508685, 0xa254, 0x4fba, {0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf}};
static const Id UNKNOWN_IID = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Id XAPO_OLD = {0xa90bc001, 0xe897, 0xe897, {0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 0}}, PARAMETERS_OLD = {0xa90bc001, 0xe897, 0xe897, {0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 1}};
static const Id XAPO_NEW = {0xa410b984, 0x9839, 0x4819, {0xa0, 0xbe, 0x28, 0x56, 0xae, 0x6b, 0x3a, 0xdb}}, PARAMETERS_NEW = {0x26d95c66, 0x80f2, 0x499a, {0xad, 0x54, 0x5a, 0xe7, 0xf0, 0x1c, 0x6d, 0x98}};
static const Id ECHO = {0x5039d740, 0xf736, 0x449a, {0x84, 0xd3, 0xa5, 0x62, 0x02, 0x55, 0x7b, 0x87}};

#pragma pack(push, 1)
struct Format { unsigned short tag, channels; u32 rate, bytes; unsigned short block, bits, extra; };
struct Buffer { u32 flags, bytes; const void *data; u32 begin, length, loop_begin, loop_length, loops; void *context; };
struct State { void *context; u32 queued; unsigned long long played; };
struct SendOne { u32 flags; void *voice; };
struct SendList { u32 count; const void *list; };
struct EffectOne { void *effect; int on; u32 channels; };
struct EffectList { u32 count; EffectOne *list; };
struct LockOne { const Format *format; u32 most; };
struct ProcessOne { float *data; u32 flags, frames; };
struct About { Id id; unsigned short name[256], copyright[256]; u32 major, minor, flags, in_least, in_most, out_least, out_most; };
struct Levels { float *peaks, *means; u32 channels; };
struct Vector { float x, y, z; };
struct Listener { Vector front, top, place, speed; void *cone; };
struct CurvePoints { float (*points)[2]; u32 count; };
struct Emitter { void *cone; Vector front, top, place, speed; float inner, inner_angle; u32 channels; float radius; float *around; CurvePoints *curves[5]; float distance, doppler; };
struct Settings { float *matrix, *delays; u32 from, to; float direct, reverb_filter, reverb, doppler, angle, away, emitter_speed, listener_speed; };
#pragma pack(pop)

API long __stdcall CoInitialize(void *);
API long __stdcall CoCreateInstance(const Id *, void *, u32, const Id *, void **);
API void *__stdcall CoTaskMemAlloc(decltype(sizeof 0));
API long __stdcall XAudio2Create(void **, u32, u32);
API long __stdcall CreateAudioVolumeMeter(void **);
API long __stdcall CreateAudioReverb(void **);
API long __cdecl CreateFX(const Id *, void **, const void *, u32);
API long __cdecl X3DAudioInitialize(u32, float, unsigned char *);
API void __cdecl X3DAudioCalculate(const unsigned char *, const Listener *, const Emitter *, u32, Settings *);

template <class R = long, class... A> static R call(void *object, int slot, A... a) { return (*(R(__stdcall ***)(void *, A...))object)[slot](object, a...); }
static bool near_to(float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; }

static HANDLE told;
static float ramp[48000]; // i / 65536

struct __declspec(novtable) VoiceNews {
    virtual void __stdcall pass_start(u32) = 0;
    virtual void __stdcall pass_end() = 0;
    virtual void __stdcall stream_end() = 0;
    virtual void __stdcall buffer_start(void *) = 0;
    virtual void __stdcall buffer_end(void *) = 0;
    virtual void __stdcall loop_end(void *) = 0;
    virtual void __stdcall failed(void *, long) = 0;
};
struct News : VoiceNews {
    char said[32];
    int count, passes, ends, slot; // slot: of SubmitSourceBuffer
    u32 thread;
    void *voice;
    const Buffer *next;
    void say_it(char what, void *context) { if (count < 30) said[count++] = what, said[count++] = (char)('0' + (int)(decltype(sizeof 0))context); }
    void __stdcall pass_start(u32) override { ++passes, thread = GetCurrentThreadId(); }
    void __stdcall pass_end() override { ++ends; }
    void __stdcall stream_end() override { say_it('X', nullptr), SetEvent(told); }
    void __stdcall buffer_start(void *c) override { say_it('S', c); }
    void __stdcall buffer_end(void *c) override
    {
        say_it('E', c);
        if (const Buffer *more = next) next = nullptr, call(voice, slot, more, (void *)nullptr); // from inside a callback
    }
    void __stdcall loop_end(void *c) override { say_it('L', c); }
    void __stdcall failed(void *, long) override { say_it('!', nullptr); }
    void begin(void *v, int s, const Buffer *n) { for (char &c : said) c = 0; count = passes = ends = 0, voice = v, slot = s, next = n; }
    bool is(const char *text) const
    {
        for (int i = 0; i < 32; ++i) if (said[i] != text[i] || !text[i]) return said[i] == text[i];
        return true;
    }
};
// 2.0 had no argument in the first one.
struct __declspec(novtable) OldVoiceNews {
    virtual void __stdcall pass_start() = 0;
    virtual void __stdcall pass_end() = 0;
    virtual void __stdcall stream_end() = 0;
    virtual void __stdcall buffer_start(void *) = 0;
    virtual void __stdcall buffer_end(void *) = 0;
    virtual void __stdcall loop_end(void *) = 0;
    virtual void __stdcall failed(void *, long) = 0;
};
struct OldNews : OldVoiceNews {
    int passes = 0;
    void __stdcall pass_start() override { ++passes; }
    void __stdcall pass_end() override {}
    void __stdcall stream_end() override { SetEvent(told); }
    void __stdcall buffer_start(void *) override {}
    void __stdcall buffer_end(void *) override {}
    void __stdcall loop_end(void *) override {}
    void __stdcall failed(void *, long) override {}
};
struct __declspec(novtable) EngineNews {
    virtual void __stdcall pass_start() = 0;
    virtual void __stdcall pass_end() = 0;
    virtual void __stdcall failed(long) = 0;
};
struct EngineCounter : EngineNews {
    int starts = 0, ends = 0;
    void __stdcall pass_start() override { ++starts; }
    void __stdcall pass_end() override { ++ends; }
    void __stdcall failed(long) override {}
};

struct __declspec(novtable) Effect {
    virtual long __stdcall QueryInterface(const Id *, void **) = 0;
    virtual u32 __stdcall AddRef() = 0;
    virtual u32 __stdcall Release() = 0;
    virtual long __stdcall about(About **) = 0;
    virtual long __stdcall takes_in(const Format *, const Format *, Format **) = 0;
    virtual long __stdcall takes_out(const Format *, const Format *, Format **) = 0;
    virtual long __stdcall initialize(const void *, u32) = 0;
    virtual void __stdcall reset() = 0;
    virtual long __stdcall lock(u32, const LockOne *, u32, const LockOne *) = 0;
    virtual void __stdcall unlock() = 0;
    virtual void __stdcall process(u32, const ProcessOne *, u32, ProcessOne *, int) = 0;
    virtual u32 __stdcall frames_in(u32) = 0;
    virtual u32 __stdcall frames_out(u32) = 0;
};
struct __declspec(novtable) Parameters {
    virtual long __stdcall QueryInterface(const Id *, void **) = 0;
    virtual u32 __stdcall AddRef() = 0;
    virtual u32 __stdcall Release() = 0;
    virtual void __stdcall set(const void *, u32) = 0;
    virtual void __stdcall get(void *, u32) = 0;
};
// Keeps what goes through it, from the first sound on, and changes how loud it is.
struct Recorder : Effect, Parameters {
    float kept[4096], by;
    u32 have, frames, channels;
    int references, locked;
    void clear() { have = 0; }
    long __stdcall QueryInterface(const Id *id, void **out) override
    {
        *out = nullptr;
        if (*id == UNKNOWN_IID || *id == XAPO_OLD || *id == XAPO_NEW) *out = static_cast<Effect *>(this);
        if (*id == PARAMETERS_OLD || *id == PARAMETERS_NEW) *out = static_cast<Parameters *>(this);
        return *out ? ++references, 0 : (long)0x80004002;
    }
    u32 __stdcall AddRef() override { return (u32)++references; }
    u32 __stdcall Release() override { return (u32)--references; }
    long __stdcall about(About **out) override
    {
        About *a = (About *)CoTaskMemAlloc(sizeof(About));
        for (u32 i = 0; i < sizeof(About) / 4; ++i) ((u32 *)a)[i] = 0;
        a->id = ECHO, a->major = 1, a->flags = 0x1f, a->in_least = a->in_most = a->out_least = a->out_most = 1;
        return *out = a, 0;
    }
    long __stdcall takes_in(const Format *, const Format *f, Format **) override { return f->tag == 3 && f->bits == 32 ? 0 : (long)0x88970001; }
    long __stdcall takes_out(const Format *, const Format *f, Format **) override { return f->tag == 3 && f->bits == 32 ? 0 : (long)0x88970001; }
    long __stdcall initialize(const void *, u32) override { return 0; }
    void __stdcall reset() override {}
    long __stdcall lock(u32 a, const LockOne *in, u32 b, const LockOne *out) override
    {
        if (a != 1 || b != 1 || in->format->channels != out->format->channels || in->most != out->most) return (long)0x80070057;
        return channels = in->format->channels, frames = in->most, ++locked, 0;
    }
    void __stdcall unlock() override { --locked; }
    void __stdcall process(u32, const ProcessOne *in, u32, ProcessOne *out, int on) override
    {
        const u32 all = in->frames * channels;
        const bool sound = have || in->flags;
        for (u32 i = 0; i < all; ++i) {
            const float value = in->data[i];
            if (sound && have < 4096) kept[have++] = value;
            out->data[i] = on ? value * by : value;
        }
        out->flags = in->flags, out->frames = in->frames;
    }
    u32 __stdcall frames_in(u32 n) override { return n; }
    u32 __stdcall frames_out(u32 n) override { return n; }
    void __stdcall set(const void *data, u32) override { by = *(const float *)data; }
    void __stdcall get(void *data, u32) override { *(float *)data = by; }
};

static News news;
static Recorder recorder;
static EngineCounter counter;
static const Format mono = {3, 1, 48000, 192000, 4, 32, 0};

// family 3: 2.0 to 2.3, 7: 2.4 to 2.7, 8: 2.8 and later. The methods' places in the tables are those of Microsoft's headers.
static void test_voices(void *engine, int family, const char *name)
{
    say(name, engine != nullptr);
    if (!engine) return;
    const int first = family == 8 ? 0 : 3, m = family == 3 ? 0 : 2; // methods that others lack
    enum { LISTEN = 3, LISTEN_NO_MORE, SOURCE, SUBMIX, MASTERING, START, STOP, COMMIT, PERFORMANCE };
    enum { DETAILS = 0, OUTPUTS, EFFECTS, ENABLE, DISABLE, EFFECT_STATE, SET_PARAMETERS, GET_PARAMETERS, VOLUME = 10, GET_VOLUME, CHANNELS, GET_CHANNELS, MATRIX, GET_MATRIX, DESTROY,
        PLAY, PAUSE, SUBMIT, FLUSH, DISCONTINUITY, EXIT_LOOP, STATE, RATIO, GET_RATIO };
    if (family != 8) {
        u32 count = 0;
        say("Initialize", !call(engine, 5, 0u, 1u));
        say("GetDeviceCount", !call(engine, 3, &count) && count == 1);
    }
    void *master = nullptr, *submix = nullptr, *voice = nullptr;
    recorder.by = 1, recorder.clear();
    EffectOne one = {static_cast<Effect *>(&recorder), 1, 2};
    EffectList chain = {1, &one};
    long made = family == 8 ? call(engine, MASTERING, &master, 2u, 48000u, 0u, (void *)nullptr, &chain, 6u) : call(engine, MASTERING + first, &master, 2u, 48000u, 0u, 0u, &chain);
    say("CreateMasteringVoice with an effect of the program", !made && master && recorder.locked == 1 && recorder.frames == 480 && recorder.channels == 2);
    say("CreateSubmixVoice", !call(engine, SUBMIX + first, &submix, 1u, 48000u, 0u, 0u, (void *)nullptr, (void *)nullptr) && submix);
    SendOne to = {0, submix};
    SendList sends = {1, family == 3 ? (const void *)&submix : &to};
    say("CreateSourceVoice", !call(engine, SOURCE + first, &voice, &mono, 0u, 2.0f, static_cast<VoiceNews *>(&news), &sends, (void *)nullptr) && voice);
    if (!master || !submix || !voice) return;
    say("RegisterForCallbacks", !call(engine, LISTEN + first, static_cast<EngineNews *>(&counter)));

    // 100 to 200, and in it 150 to 180 once more, then from the callback another buffer.
    const Buffer a = {0, sizeof ramp, ramp, 100, 100, 150, 30, 1, (void *)1}, b = {0x40, sizeof ramp, ramp, 1000, 830, 0, 0, 0, (void *)2};
    news.begin(voice, SUBMIT + m, &b);
    const float matrix[] = {1, 0.25f};
    say("SetOutputMatrix", !call(submix, MATRIX + m, (void *)nullptr, 1u, 2u, matrix, 0u));
    say("SetVolume", !call(voice, VOLUME + m, 0.5f, 0u));
    say("SubmitSourceBuffer", !call(voice, SUBMIT + m, &a, (void *)nullptr));
    State state = {};
    const auto look = [&] { family == 8 ? call<void>(voice, STATE + m, &state, 0u) : call<void>(voice, STATE + m, &state); }; // it got flags with 2.8
    look();
    say("GetState", state.queued == 1 && state.context == (void *)1 && !state.played);
    say("Start", !call(voice, PLAY + m, 0u, 0u));
    say("it ends", WaitForSingleObject(told, 5000) == 0);
    say("callbacks in their order", news.is("S1L1E1S2E2X0"));
    say("on a thread that is not the program's", news.passes >= 2 && news.thread && news.thread != GetCurrentThreadId());
    const float *k = recorder.kept;
    const float unit = 0.5f / 65536;
    say("samples", recorder.have >= 1920 && near_to(k[0], 100 * unit) && near_to(k[2 * 79], 179 * unit) && near_to(k[2 * 80], 150 * unit) && near_to(k[2 * 129], 199 * unit)
        && near_to(k[2 * 130], 1000 * unit) && near_to(k[2 * 900], 1770 * unit));
    say("each side as loud as it should be", near_to(k[2 * 900 + 1] * 4, 1770 * unit));
    look();
    say("all is played", !state.queued && !state.context);

    // At another pitch, and stopped by the program.
    recorder.clear();
    float value = 0;
    say("SetFrequencyRatio", !call(voice, RATIO + m, 1.5f, 0u));
    call<void>(voice, GET_RATIO + m, &value);
    say("GetFrequencyRatio", value == 1.5f);
    const Buffer c = {0x40, sizeof ramp, ramp, 0, 1440, 0, 0, 0, (void *)3};
    news.begin(voice, SUBMIT + m, nullptr);
    call(voice, SUBMIT + m, &c, (void *)nullptr);
    say("it ends too", WaitForSingleObject(told, 5000) == 0);
    say("pitch", near_to(k[2 * 100], 150 * unit) && near_to(k[2 * 601], 901.5f * unit));
    recorder.by = 0;
    float quiet = 0.125f, back = 0;
    say("parameters of the program's effect", !call(master, SET_PARAMETERS, 0u, &quiet, 4u, 0u) && !call(master, GET_PARAMETERS, 0u, &back, 4u));
    for (int i = 0; i < 100 && back != 0.125f; ++i) Sleep(50), call(master, GET_PARAMETERS, 0u, &back, 4u); // the sound thread may have to wait
    say("arrive", back == 0.125f);
    say("the engine's callbacks", counter.starts >= 4 && counter.starts - counter.ends <= 1);

    // The volume meter: its levels hold pointers.
    void *meter = nullptr;
    say("CreateAudioVolumeMeter", !CreateAudioVolumeMeter(&meter) && meter);
    one = {meter, 1, 1};
    say("SetEffectChain", !call(voice, EFFECTS, &chain));
    Buffer loud = {0, 4800 * 4, ramp + 40000, 0, 0, 0, 0, 255, (void *)4};
    call(voice, SUBMIT + m, &loud, (void *)nullptr);
    Sleep(60);
    float peak = 0, mean = 0;
    Levels levels = {&peak, &mean, 1};
    say("levels", !call(voice, GET_PARAMETERS, 0u, &levels, (u32)sizeof levels) && peak > 0.6f && peak < 0.7f && mean > 0.6f && mean <= peak);
    say("ExitLoop", !call(voice, EXIT_LOOP + m, 0u));
    say("Stop", !call(voice, PAUSE + m, 0u, 0u) && !call(voice, FLUSH + m));
    const auto ended = [] { return news.said[news.count - 2] == 'E' && news.said[news.count - 1] == '4'; };
    for (int i = 0; i < 100 && !ended(); ++i) Sleep(30);
    say("the flushed buffer ends", ended());
    say("SetEffectChain with none", !call(voice, EFFECTS, (void *)nullptr) && call<u32>(meter, 2) == 0);
    call<void>(engine, LISTEN_NO_MORE + first, static_cast<EngineNews *>(&counter));
    void *const all[] = {voice, submix, master};
    for (void *each : all) call<void>(each, DESTROY + m);
    say("the program's effect is let go", recorder.references == 0 && recorder.locked == 0);
    say("Release", call<u32>(engine, 2) == 0);
}

static void test_effects()
{
    void *echo = nullptr, *effect = nullptr, *parameters = nullptr, *reverb = nullptr;
    const float longest = 100;
    say("CreateFX", !CreateFX(&ECHO, &echo, &longest, 4) && echo);
    About *about = nullptr;
    say("an effect's interface", !call(echo, 0, &XAPO_NEW, &effect) && effect && !call(effect, 3, &about) && about && about->id == ECHO && about->in_most == 1);
    say("its parameters", !call(echo, 0, &PARAMETERS_NEW, &parameters) && parameters);
    float now[3] = {};
    call<void>(parameters, 4, now, 12u);
    say("have their usual values", now[0] == 0.5f && now[1] == 0.5f);
    // One pass of it, called by the program.
    static const Format format = {3, 1, 48000, 192000, 4, 32, 0};
    const LockOne lock = {&format, 480};
    const float wish[] = {0.5f, 0, 5};
    call<void>(parameters, 3, wish, 12u);
    static float in[480], out[480];
    in[0] = 1;
    const ProcessOne from = {in, 1, 480};
    ProcessOne to = {out, 0, 480};
    say("LockForProcess", !call(effect, 8, 1u, &lock, 1u, &lock));
    call<void>(effect, 10, 1u, &from, 1u, &to, 1);
    say("Process", to.flags == 1 && to.frames == 480 && near_to(out[0], 0.5f) && near_to(out[240], 0.5f) && near_to(out[100], 0));
    call<void>(effect, 9);
    call<u32>(effect, 2), call<u32>(parameters, 2);
    say("it ends", call<u32>(echo, 2) == 0);
    say("CreateAudioReverb", !CreateAudioReverb(&reverb) && reverb && call<u32>(reverb, 2) == 0);
}

static void test_3d()
{
    unsigned char handle[20];
    say("X3DAudioInitialize", !X3DAudioInitialize(3, 340, handle));
    Listener ears = {{0, 0, 1}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}, nullptr};
    float points[][2] = {{0, 1}, {1, 0.2f}};
    CurvePoints curve = {points, 2};
    Emitter thing = {};
    thing.front = {0, 0, 1}, thing.top = {0, 1, 0}, thing.place = {5, 0, 0}, thing.speed = {-34, 0, 0}, thing.channels = 1, thing.distance = 10, thing.doppler = 1, thing.curves[0] = &curve;
    float matrix[2] = {9, 9};
    Settings out = {};
    out.matrix = matrix, out.from = 1, out.to = 2;
    X3DAudioCalculate(handle, &ears, &thing, 0x21, &out);
    say("X3DAudioCalculate", near_to(matrix[0], 0) && near_to(matrix[1], 0.6f) && near_to(out.away, 5) && near_to(out.doppler, 340.0f / 306) && out.matrix == matrix);
}

static void test_xaudio2()
{
    told = CreateEventA(nullptr, 0, 0, nullptr);
    for (int i = 0; i < 48000; ++i) ramp[i] = (float)i / 65536;
    CoInitialize(nullptr);
    void *engine = nullptr;
    say("XAudio2Create", !XAudio2Create(&engine, 0, 0xffffffff));
    test_voices(engine, 8, "-- 2.9");
    engine = nullptr, CoCreateInstance(&ENGINE_27, nullptr, 1, &ENGINE_IID, &engine);
    test_voices(engine, 7, "-- 2.7");
    engine = nullptr, CoCreateInstance(&ENGINE_23, nullptr, 1, &ENGINE_IID, &engine);
    test_voices(engine, 3, "-- 2.3");

    // 2.0, whose first callback had no argument.
    static OldNews old;
    void *master = nullptr, *voice = nullptr;
    engine = nullptr, CoCreateInstance(&ENGINE_20, nullptr, 1, &ENGINE_IID, &engine);
    say("-- 2.0", engine && !call(engine, 5, 0u, 1u) && !call(engine, 10, &master, 0u, 0u, 0u, 0u, (void *)nullptr));
    say("a voice", !call(engine, 8, &voice, &mono, 0u, 2.0f, static_cast<OldVoiceNews *>(&old), (void *)nullptr, (void *)nullptr) && voice);
    const Buffer a = {0x40, 4800 * 4, ramp, 0, 0, 0, 0, 0, nullptr};
    call(voice, 19, &a, (void *)nullptr), call(voice, 17, 0u, 0u);
    say("plays", WaitForSingleObject(told, 5000) == 0 && old.passes >= 10);
    call<void>(voice, 16), call<void>(master, 16);
    say("Release", call<u32>(engine, 2) == 0);

    test_effects();
    test_3d();
    void *library = LoadLibraryA("XAudio2_9.dll");
    say("LoadLibrary and GetProcAddress", library && GetProcAddress(library, "XAudio2Create"));
}
