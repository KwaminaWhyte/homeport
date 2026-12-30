/* A compiled effect (fx_2_0), as lists. */
#ifndef KIT_D3DX_EFFECT_FILE_H
#define KIT_D3DX_EFFECT_FILE_H

#include "../../include_d3d9/d3dx9effect.h"
#include "memory.h"

#include <memory>
#include <vector>

struct KitEffectFile {
    enum : size_t { TOO_MANY = 1 << 18, NONE = size_t(-1) };

    /* A value with a name and a type: a parameter, an element or member of one, an annotation, or what a setting is set to. */
    struct Value {
        D3DXPARAMETER_DESC desc = {};
        size_t first_element = 0, first_member = 0, first_annotation = 0; /* places in values */
        size_t words = 0;                                                 /* its place in words: numbers, or places in objects */
        size_t first_setting = 0;                                         /* a sampler has settings of its own */
        UINT settings = 0, word_count = 0;
    };
    /* What the compiler worked out for a setting that is no plain value. */
    enum class From { VALUE, CODE, NAME, ELEMENT }; /* a shader or an expression; a parameter; an element of an array whose place is worked out */
    struct Setting {
        DWORD operation = 0, index = 0;
        size_t value = 0;
        From from = From::VALUE;
        const BYTE *data = nullptr;
        UINT bytes = 0;
    };
    struct Group { /* a technique has passes, a pass has settings */
        LPCSTR name = nullptr;
        size_t first_annotation = 0, first = 0;
        UINT annotations = 0, count = 0;
    };
    struct Data { const BYTE *data = nullptr; UINT bytes = 0; };

    std::unique_ptr<KitD3dxBlock> block; /* the file; names and shaders stay in it */
    size_t bytes = 0;
    UINT parameters = 0; /* the first of the values */
    std::vector<Value> values;
    std::vector<DWORD> words;
    std::vector<Setting> settings;
    std::vector<Group> techniques, passes;
    std::vector<Data> objects;

    HRESULT read(const void *data, size_t size);

private:
    struct Reader;
};

#endif
