/* Reads a compiled effect (fx_2_0). Microsoft has not described these files. What stands where was learned from reading
 * MojoShader (see Credits in the README), and checked with the effects of a game; the code is the kit's own. A file is a word that
 * says what it is, the distance to the lists, the types and values, and then the lists: parameters, techniques with their
 * passes and settings, and the objects (texts and shaders). Places are counted from the end of the second word. */
#include "effect_file.h"

#include <climits>
#include <cstring>

namespace {
enum : size_t { BASE = 8 };
enum : DWORD { FX_2_0 = 0xfeff0901, NO_TECHNIQUE = 0xffffffff };
enum : int { TOO_DEEP = 16 };
bool is_shader(D3DXPARAMETER_TYPE type) { return type == D3DXPT_PIXELSHADER || type == D3DXPT_VERTEXSHADER; }
bool is_sampler(D3DXPARAMETER_TYPE type) { return type >= D3DXPT_SAMPLER && type <= D3DXPT_SAMPLERCUBE; }
}

struct KitEffectFile::Reader {
    KitEffectFile &f;
    size_t at = 0;
    bool good = true;

    /* Everything outside the file reads as 0, and makes the file a bad one. */
    DWORD word(size_t place)
    {
        DWORD value = 0;
        if (place > f.bytes || f.bytes - place < 4) good = false;
        else memcpy(&value, f.block->data() + place, 4);
        return value;
    }
    DWORD next() { const DWORD value = word(at); return at += 4, value; }
    DWORD far_word(size_t offset, size_t i = 0) { return word(BASE + offset + 4 * i); }
    /* How many there are: no more than there is room for in the file, when each takes so many bytes. */
    UINT count(DWORD value, size_t each)
    {
        if (value <= f.bytes / each && value < TOO_MANY) return value;
        return good = false, 0;
    }
    LPCSTR text(size_t offset)
    {
        const DWORD length = far_word(offset);
        if (!length) return nullptr;
        const size_t place = BASE + offset + 4;
        if (!good || place > f.bytes || length > f.bytes - place || f.block->data()[place + length - 1]) return good = false, nullptr;
        return reinterpret_cast<LPCSTR>(f.block->data() + place);
    }
    size_t more(size_t many) /* new values, one after the other */
    {
        const size_t first = f.values.size();
        if (first + many > TOO_MANY) return good = false, 0;
        return f.values.resize(first + many), first;
    }

    /* Reads the type into the value at `me`, with its elements and members, and their numbers from the place `value`, which goes on.
     * Gives the length of the type. */
    size_t typed(size_t me, size_t type, size_t &value, DWORD flags, int depth, bool one = false)
    {
        Value v;
        D3DXPARAMETER_DESC &d = v.desc;
        const DWORD what = far_word(type), kind = far_word(type, 1);
        if (what > D3DXPT_VERTEXFRAGMENT || kind > D3DXPC_STRUCT || depth > TOO_DEEP) return good = false, 0;
        d.Type = D3DXPARAMETER_TYPE(what), d.Class = D3DXPARAMETER_CLASS(kind), d.Name = text(far_word(type, 2)), d.Semantic = text(far_word(type, 3));
        d.Flags = flags;
        const UINT elements = count(far_word(type, 4), 1);
        size_t length = 20;
        v.words = f.words.size();
        if (kind < D3DXPC_OBJECT) {
            d.Columns = far_word(type, 5), d.Rows = far_word(type, 6), length = 28;
            if (!d.Rows || !d.Columns || d.Rows > 4 || d.Columns > 4 || d.Type < D3DXPT_BOOL || d.Type > D3DXPT_FLOAT) return good = false, 0;
        } else if (kind == D3DXPC_STRUCT) {
            d.StructMembers = count(far_word(type, 5), 20), length = 24;
        } else if (d.Type < D3DXPT_STRING) return good = false, 0;
        if (elements && !one) {
            d.Elements = elements;
            const size_t first = more(elements);
            for (UINT i = 0; i < elements && good; ++i) length = typed(first + i, type, value, flags, depth + 1, true);
            v.first_element = first;
            if (good) v.first_member = f.values[first].first_member;
        } else if (kind == D3DXPC_STRUCT) {
            const size_t first = more(d.StructMembers);
            for (UINT i = 0; i < d.StructMembers && good; ++i) length += typed(first + i, type + length, value, flags, depth + 1);
            v.first_member = first;
        } else if (is_sampler(d.Type)) {
            const UINT many = count(far_word(value), 16);
            value += 4;
            v.settings = many, v.first_setting = f.settings.size();
            f.settings.resize(v.first_setting + many);
            for (UINT i = 0; i < many && good; ++i, value += 16) {
                const Setting s = setting(BASE + value, depth + 1);
                f.settings[v.first_setting + i] = s;
            }
        } else {
            const UINT many = kind == D3DXPC_OBJECT ? 1 : d.Rows * d.Columns;
            if (f.words.size() + many > TOO_MANY * 4) return good = false, 0;
            for (UINT i = 0; i < many; ++i, value += 4) f.words.push_back(far_word(value));
        }
        if (!good) return 0;
        v.word_count = UINT(f.words.size() - v.words);
        d.Bytes = 0;
        if (d.Elements) for (UINT i = 0; i < d.Elements; ++i) d.Bytes += f.values[v.first_element + i].desc.Bytes;
        else if (kind == D3DXPC_STRUCT) for (UINT i = 0; i < d.StructMembers; ++i) d.Bytes += f.values[v.first_member + i].desc.Bytes;
        else d.Bytes = kind == D3DXPC_OBJECT ? UINT(sizeof(void *)) : v.word_count * 4;
        f.values[me] = v;
        return length;
    }
    Setting setting(size_t place, int depth)
    {
        Setting s;
        s.operation = word(place), s.index = word(place + 4);
        s.value = more(1);
        size_t value = word(place + 12);
        if (good) typed(s.value, word(place + 8), value, 0, depth);
        return s;
    }
    void annotations(size_t &first, UINT &many, DWORD number)
    {
        many = count(number, 8), first = more(many);
        for (UINT i = 0; i < many && good; ++i) {
            const size_t type = next();
            size_t value = next();
            typed(first + i, type, value, D3DX_PARAMETER_ANNOTATION, 0);
        }
    }

    void lists()
    {
        at = BASE + size_t(next());
        if (at % 4) good = false; /* what follows is read as words */
        f.parameters = count(next(), 16);
        const UINT techniques = count(next(), 12);
        next(); /* not needed: it grows with the samplers and passes */
        f.objects.resize(count(next(), 1));
        more(f.parameters);
        for (UINT i = 0; i < f.parameters && good; ++i) {
            const size_t type = next();
            size_t value = next(), first = 0;
            const DWORD flags = next();
            UINT many = 0;
            annotations(first, many, next());
            if (good) typed(i, type, value, flags, 0);
            f.values[i].first_annotation = first, f.values[i].desc.Annotations = many;
        }
        for (UINT i = 0; i < techniques && good; ++i) {
            Group t;
            t.name = text(next());
            const DWORD many = next();
            t.count = count(next(), 12), t.first = f.passes.size();
            annotations(t.first_annotation, t.annotations, many);
            for (UINT j = 0; j < t.count && good; ++j) {
                Group p;
                p.name = text(next());
                const DWORD notes = next();
                p.count = count(next(), 16);
                annotations(p.first_annotation, p.annotations, notes);
                p.first = f.settings.size();
                if (p.first + p.count > TOO_MANY) good = false;
                if (!good) return;
                f.settings.resize(p.first + p.count);
                for (UINT k = 0; k < p.count && good; ++k, at += 16) {
                    const Setting s = setting(at, 1);
                    f.settings[p.first + k] = s;
                }
                f.passes.push_back(p);
            }
            f.techniques.push_back(t);
        }
        if (good) contents();
    }
    Data block()
    {
        Data d;
        d.bytes = next();
        if (!good || at > f.bytes || d.bytes > f.bytes - at) return good = false, d;
        d.data = f.block->data() + at;
        at += (size_t(d.bytes) + 3) & ~size_t(3);
        return d;
    }
    void contents() /* of the objects, and of the settings that have more than a value */
    {
        const UINT small = count(next(), 8), large = count(next(), 24);
        for (UINT i = 0; i < small && good; ++i) {
            const DWORD which = next();
            const Data d = block();
            if (!good || which >= f.objects.size()) { good = false; return; }
            f.objects[which] = d;
        }
        for (UINT i = 0; i < large && good; ++i) {
            const DWORD technique = next(), owner = next(), element = next(), which = next(), kind = next();
            const Data d = block();
            if (!good) return;
            size_t first = 0, many = 0;
            if (technique == NO_TECHNIQUE) {
                if (owner >= f.parameters) { good = false; return; }
                const Value *v = &f.values[owner];
                if (v->desc.Elements && element < v->desc.Elements) v = &f.values[v->first_element + element];
                first = v->first_setting, many = v->settings;
            } else {
                if (technique >= f.techniques.size() || owner >= f.techniques[technique].count) { good = false; return; }
                const Group &pass = f.passes[f.techniques[technique].first + owner];
                first = pass.first, many = pass.count;
            }
            if (which >= many || kind > 2) { good = false; return; }
            Setting &s = f.settings[first + which];
            s.from = kind == 0 ? From::CODE : kind == 1 ? From::NAME : From::ELEMENT, s.data = d.data, s.bytes = d.bytes;
            if (s.from == From::NAME && (!d.bytes || d.data[d.bytes - 1])) good = false;
        }
    }
    void check_objects() /* a value that names an object names one that there is */
    {
        for (const Value &v : f.values) {
            if (v.desc.Class == D3DXPC_OBJECT && !v.desc.Elements && v.word_count && f.words[v.words] >= f.objects.size()) good = false;
            if (!good || v.desc.Class != D3DXPC_OBJECT || v.desc.Elements || !v.word_count) continue;
            const Data &d = f.objects[f.words[v.words]];
            if (v.desc.Type == D3DXPT_STRING && d.bytes && d.data[d.bytes - 1]) good = false;
            if (is_shader(v.desc.Type) && d.bytes && !kit_d3dx_whole_shader(d.data, d.bytes)) good = false;
        }
        for (const Setting &s : f.settings) {
            const Value &v = f.values[s.value];
            if (s.from == From::CODE && is_shader(v.desc.Type) && s.bytes && !kit_d3dx_whole_shader(s.data, s.bytes)) good = false;
        }
    }
};

HRESULT KitEffectFile::read(const void *data, size_t size)
{
    DWORD first = 0;
    if (size < 24 || size > INT_MAX) return D3DXERR_INVALIDDATA;
    memcpy(&first, data, 4);
    if (first != FX_2_0) return D3DXERR_INVALIDDATA;
    block = std::make_unique<KitD3dxBlock>(size), bytes = size;
    if (!block->data()) return E_OUTOFMEMORY;
    memcpy(block->data(), data, size);
    Reader reader{*this, 4};
    reader.lists();
    if (reader.good) reader.check_objects();
    return reader.good ? D3D_OK : D3DXERR_INVALIDDATA;
}
