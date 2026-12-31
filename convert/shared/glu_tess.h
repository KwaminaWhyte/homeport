// The tessellator of glu32.dll for programs of 32 and 64 bits: Apple's own does the work, and what it finds goes to the program's
// functions. A tessellator of the program is one of these. Side tells how a bridge calls the program: Word is a pointer's size
// there, call(function, arguments, count) calls it, and room(size) and drop(place) give memory that it can read.
#ifndef CONVERT_GLU_TESS_H
#define CONVERT_GLU_TESS_H

namespace glu_tess {

enum : GLenum { BEGIN = 100100, VERTEX, END, ERROR_FOUND, EDGE_FLAG, COMBINE, DATA = 6 }; // each has a second kind, 6 above, that gets the polygon's data
using Plain = void (*)();
template <class F> F mac(const char *name) { return reinterpret_cast<F>(kit_gl_function(name)); }

template <class Side> class Tessellator {
    using Word = typename Side::Word;
    struct Crossing { double at[3]; Word data[4]; float weights[4]; Word out; };

public:
    static Tessellator *make()
    {
        kit_gl_ready();
        static const auto f = mac<void *(*)()>("gluNewTess");
        void *own = f ? f() : nullptr;
        return own ? new Tessellator(own) : nullptr;
    }
    ~Tessellator()
    {
        static const auto f = mac<void (*)(void *)>("gluDeleteTess");
        f(own_);
        if (crossing_) Side::drop(crossing_);
    }
    // For the calls that get nothing but the tessellator and plain numbers.
    template <class... A> void pass(const char *name, A... arguments)
    {
        busy() = this; // GLU knows no data outside a polygon, and it can find an error there
        mac<void (*)(void *, A...)>(name)(own_, arguments...);
    }

    void begin(Word data) { data_ = data, pass("gluTessBeginPolygon", static_cast<void *>(this)); }
    // The calls of GLU 1.1, which the newer ones are said to stand for.
    void begin_old() { begin(0), pass("gluTessBeginContour"); }
    void next_old() { pass("gluTessEndContour"), pass("gluTessBeginContour"); }
    void end_old() { pass("gluTessEndContour"), pass("gluTessEndPolygon"); }
    void vertex(const double *at, Word data)
    {
        static const auto f = mac<void (*)(void *, const double *, void *)>("gluTessVertex");
        f(own_, at, reinterpret_cast<void *>(static_cast<uintptr_t>(data)));
    }
    void callback(GLenum which, Word function)
    {
        const GLenum kind = which >= BEGIN + DATA ? which - DATA : which;
        if (which < BEGIN || kind > COMBINE) return pass("gluTessCallback", which, static_cast<Plain>(nullptr)); // tells the program of its error
        functions_[which != kind][kind - BEGIN] = function;
        static const Plain calls[] = {reinterpret_cast<Plain>(on_begin), reinterpret_cast<Plain>(on_vertex), reinterpret_cast<Plain>(on_end),
                                      reinterpret_cast<Plain>(on_error), reinterpret_cast<Plain>(on_edge), reinterpret_cast<Plain>(on_combine)};
        const bool any = functions_[0][kind - BEGIN] || functions_[1][kind - BEGIN];
        pass("gluTessCallback", kind + DATA, any ? calls[kind - BEGIN] : nullptr);
    }

private:
    explicit Tessellator(void *own) : own_(own) {}
    template <size_t N> static void tell(void *data, GLenum kind, const Word (&words)[N]) // the last word is the polygon's data
    {
        const auto *self = static_cast<const Tessellator *>(data);
        if (const Word f = self->functions_[1][kind - BEGIN]) Side::call(f, words, static_cast<int>(N));
        else if (const Word plain = self->functions_[0][kind - BEGIN]) Side::call(plain, words, static_cast<int>(N) - 1);
    }
    static Word data_of(void *data) { return static_cast<Tessellator *>(data)->data_; }
    static Word word(void *vertex) { return static_cast<Word>(reinterpret_cast<uintptr_t>(vertex)); }
    static void on_begin(GLenum kind, void *data) { tell(data, BEGIN, {kind, data_of(data)}); }
    static void on_vertex(void *vertex, void *data) { tell(data, VERTEX, {word(vertex), data_of(data)}); }
    static void on_end(void *data) { tell(data, END, {data_of(data)}); }
    static Tessellator *&busy() { static Tessellator *one; return one; }
    static void on_error(GLenum error, void *data)
    {
        if (!data) data = busy();
        tell(data, ERROR_FOUND, {error, data_of(data)});
    }
    static void on_edge(GLboolean edge, void *data) { tell(data, EDGE_FLAG, {edge, data_of(data)}); }
    static void on_combine(const double at[3], void *of[4], const float weights[4], void **out, void *data)
    {
        auto *self = static_cast<Tessellator *>(data);
        if (!self->crossing_) self->crossing_ = static_cast<Crossing *>(Side::room(sizeof(Crossing)));
        Crossing *c = self->crossing_;
        for (int i = 0; i < 3; ++i) c->at[i] = at[i];
        for (int i = 0; i < 4; ++i) c->data[i] = word(of[i]), c->weights[i] = weights[i];
        c->out = 0;
        tell(data, COMBINE, {Side::address(c->at), Side::address(c->data), Side::address(c->weights), Side::address(&c->out), self->data_});
        *out = reinterpret_cast<void *>(static_cast<uintptr_t>(c->out));
    }

    void *own_;
    Word functions_[2][6] = {}, data_ = 0;
    Crossing *crossing_ = nullptr;
};

} // namespace glu_tess
#endif
