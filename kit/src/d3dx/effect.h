/* ID3DXEffect: the object behind it. effect.cpp has names, values and creation. */
#ifndef KIT_D3DX_EFFECT_H
#define KIT_D3DX_EFFECT_H

#include "../d3d9/d3dx_math.h"
#include "effect_program.h"
#include "manager.h"

#include <map>
#include <utility>


class KitEffectPool;

/* A number of a parameter of one type, as another type has it. */
DWORD kit_d3dx_converted(DWORD bits, D3DXPARAMETER_TYPE from, D3DXPARAMETER_TYPE to);

/* Keeps an object of Direct3D. */
template <class T> class KitKept {
public:
    KitKept() = default;
    KitKept(const KitKept &other) : object_(other.object_) { if (object_) object_->AddRef(); }
    KitKept &operator=(KitKept other) { return std::swap(object_, other.object_), *this; }
    ~KitKept() { if (object_) object_->Release(); }
    void keep(T *object) { if (object) object->AddRef(); take(object); }
    void take(T *object) { if (object_) object_->Release(); object_ = object; } /* with the caller's reference */
    T *get() const { return object_; }

private:
    T *object_ = nullptr;
};

class KitEffect final : public ID3DXEffect {
public:
    KitEffect(IDirect3DDevice9 *device, DWORD flags) : device_(device), flags_(flags) { device_->AddRef(); }
    KitEffect(const KitEffect &) = delete;
    KitEffect &operator=(const KitEffect &) = delete;
    HRESULT fill(const void *data, size_t bytes, ID3DXEffectPool *pool);

    /* The numbers of the operations that a pass sets, as the compiler counts them. */
    enum Operation : DWORD { VERTEX_SHADER = 146, PIXEL_SHADER = 147 };

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override;
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE GetDesc(D3DXEFFECT_DESC *desc) override;
    HRESULT STDMETHODCALLTYPE GetParameterDesc(D3DXHANDLE parameter, D3DXPARAMETER_DESC *desc) override;
    HRESULT STDMETHODCALLTYPE GetTechniqueDesc(D3DXHANDLE technique, D3DXTECHNIQUE_DESC *desc) override;
    HRESULT STDMETHODCALLTYPE GetPassDesc(D3DXHANDLE pass, D3DXPASS_DESC *desc) override;
    HRESULT STDMETHODCALLTYPE GetFunctionDesc(D3DXHANDLE, D3DXFUNCTION_DESC *) override { return D3DERR_INVALIDCALL; } /* compiled files have none */
    D3DXHANDLE STDMETHODCALLTYPE GetParameter(D3DXHANDLE parent, UINT index) override;
    D3DXHANDLE STDMETHODCALLTYPE GetParameterByName(D3DXHANDLE parent, LPCSTR name) override;
    D3DXHANDLE STDMETHODCALLTYPE GetParameterBySemantic(D3DXHANDLE parent, LPCSTR semantic) override;
    D3DXHANDLE STDMETHODCALLTYPE GetParameterElement(D3DXHANDLE parent, UINT index) override;
    D3DXHANDLE STDMETHODCALLTYPE GetTechnique(UINT index) override;
    D3DXHANDLE STDMETHODCALLTYPE GetTechniqueByName(LPCSTR name) override;
    D3DXHANDLE STDMETHODCALLTYPE GetPass(D3DXHANDLE technique, UINT index) override;
    D3DXHANDLE STDMETHODCALLTYPE GetPassByName(D3DXHANDLE technique, LPCSTR name) override;
    D3DXHANDLE STDMETHODCALLTYPE GetFunction(UINT) override { return nullptr; }
    D3DXHANDLE STDMETHODCALLTYPE GetFunctionByName(LPCSTR) override { return nullptr; }
    D3DXHANDLE STDMETHODCALLTYPE GetAnnotation(D3DXHANDLE object, UINT index) override;
    D3DXHANDLE STDMETHODCALLTYPE GetAnnotationByName(D3DXHANDLE object, LPCSTR name) override;

    HRESULT STDMETHODCALLTYPE SetValue(D3DXHANDLE parameter, LPCVOID data, UINT bytes) override;
    HRESULT STDMETHODCALLTYPE GetValue(D3DXHANDLE parameter, LPVOID data, UINT bytes) override;
    HRESULT STDMETHODCALLTYPE SetBool(D3DXHANDLE h, BOOL value) override { return set_one(h, D3DXPT_BOOL, &value); }
    HRESULT STDMETHODCALLTYPE GetBool(D3DXHANDLE h, BOOL *value) override { return get_one(h, D3DXPT_BOOL, value); }
    HRESULT STDMETHODCALLTYPE SetBoolArray(D3DXHANDLE h, const BOOL *values, UINT count) override { return set_row(h, D3DXPT_BOOL, values, count); }
    HRESULT STDMETHODCALLTYPE GetBoolArray(D3DXHANDLE h, BOOL *values, UINT count) override { return get_row(h, D3DXPT_BOOL, values, count); }
    HRESULT STDMETHODCALLTYPE SetInt(D3DXHANDLE h, INT value) override { return set_one(h, D3DXPT_INT, &value); }
    HRESULT STDMETHODCALLTYPE GetInt(D3DXHANDLE h, INT *value) override { return get_one(h, D3DXPT_INT, value); }
    HRESULT STDMETHODCALLTYPE SetIntArray(D3DXHANDLE h, const INT *values, UINT count) override { return set_row(h, D3DXPT_INT, values, count); }
    HRESULT STDMETHODCALLTYPE GetIntArray(D3DXHANDLE h, INT *values, UINT count) override { return get_row(h, D3DXPT_INT, values, count); }
    HRESULT STDMETHODCALLTYPE SetFloat(D3DXHANDLE h, FLOAT value) override { return set_one(h, D3DXPT_FLOAT, &value); }
    HRESULT STDMETHODCALLTYPE GetFloat(D3DXHANDLE h, FLOAT *value) override { return get_one(h, D3DXPT_FLOAT, value); }
    HRESULT STDMETHODCALLTYPE SetFloatArray(D3DXHANDLE h, const FLOAT *values, UINT count) override { return set_row(h, D3DXPT_FLOAT, values, count); }
    HRESULT STDMETHODCALLTYPE GetFloatArray(D3DXHANDLE h, FLOAT *values, UINT count) override { return get_row(h, D3DXPT_FLOAT, values, count); }
    HRESULT STDMETHODCALLTYPE SetVector(D3DXHANDLE h, const D3DXVECTOR4 *vector) override { return set_vectors(h, vector, 1, false); }
    HRESULT STDMETHODCALLTYPE GetVector(D3DXHANDLE h, D3DXVECTOR4 *vector) override { return get_vectors(h, vector, 1, false); }
    HRESULT STDMETHODCALLTYPE SetVectorArray(D3DXHANDLE h, const D3DXVECTOR4 *vectors, UINT count) override { return set_vectors(h, vectors, count, true); }
    HRESULT STDMETHODCALLTYPE GetVectorArray(D3DXHANDLE h, D3DXVECTOR4 *vectors, UINT count) override { return get_vectors(h, vectors, count, true); }
    HRESULT STDMETHODCALLTYPE SetMatrix(D3DXHANDLE h, const D3DXMATRIX *m) override { return set_matrices(h, m, nullptr, 1, false, false); }
    HRESULT STDMETHODCALLTYPE GetMatrix(D3DXHANDLE h, D3DXMATRIX *m) override { return get_matrices(h, m, nullptr, 1, false, false); }
    HRESULT STDMETHODCALLTYPE SetMatrixArray(D3DXHANDLE h, const D3DXMATRIX *m, UINT count) override { return set_matrices(h, m, nullptr, count, true, false); }
    HRESULT STDMETHODCALLTYPE GetMatrixArray(D3DXHANDLE h, D3DXMATRIX *m, UINT count) override { return get_matrices(h, m, nullptr, count, true, false); }
    HRESULT STDMETHODCALLTYPE SetMatrixPointerArray(D3DXHANDLE h, const D3DXMATRIX **m, UINT count) override { return set_matrices(h, nullptr, m, count, true, false); }
    HRESULT STDMETHODCALLTYPE GetMatrixPointerArray(D3DXHANDLE h, D3DXMATRIX **m, UINT count) override { return get_matrices(h, nullptr, m, count, true, false); }
    HRESULT STDMETHODCALLTYPE SetMatrixTranspose(D3DXHANDLE h, const D3DXMATRIX *m) override { return set_matrices(h, m, nullptr, 1, false, true); }
    HRESULT STDMETHODCALLTYPE GetMatrixTranspose(D3DXHANDLE h, D3DXMATRIX *m) override { return get_matrices(h, m, nullptr, 1, false, true); }
    HRESULT STDMETHODCALLTYPE SetMatrixTransposeArray(D3DXHANDLE h, const D3DXMATRIX *m, UINT count) override { return set_matrices(h, m, nullptr, count, true, true); }
    HRESULT STDMETHODCALLTYPE GetMatrixTransposeArray(D3DXHANDLE h, D3DXMATRIX *m, UINT count) override { return get_matrices(h, m, nullptr, count, true, true); }
    HRESULT STDMETHODCALLTYPE SetMatrixTransposePointerArray(D3DXHANDLE h, const D3DXMATRIX **m, UINT count) override { return set_matrices(h, nullptr, m, count, true, true); }
    HRESULT STDMETHODCALLTYPE GetMatrixTransposePointerArray(D3DXHANDLE h, D3DXMATRIX **m, UINT count) override { return get_matrices(h, nullptr, m, count, true, true); }
    HRESULT STDMETHODCALLTYPE SetString(D3DXHANDLE parameter, LPCSTR text) override;
    HRESULT STDMETHODCALLTYPE GetString(D3DXHANDLE parameter, LPCSTR *text) override;
    HRESULT STDMETHODCALLTYPE SetTexture(D3DXHANDLE parameter, LPDIRECT3DBASETEXTURE9 texture) override;
    HRESULT STDMETHODCALLTYPE GetTexture(D3DXHANDLE parameter, LPDIRECT3DBASETEXTURE9 *texture) override;
    HRESULT STDMETHODCALLTYPE GetPixelShader(D3DXHANDLE parameter, LPDIRECT3DPIXELSHADER9 *shader) override;
    HRESULT STDMETHODCALLTYPE GetVertexShader(D3DXHANDLE parameter, LPDIRECT3DVERTEXSHADER9 *shader) override;
    HRESULT STDMETHODCALLTYPE SetArrayRange(D3DXHANDLE parameter, UINT start, UINT stop) override;

    HRESULT STDMETHODCALLTYPE GetPool(LPD3DXEFFECTPOOL *pool) override;
    HRESULT STDMETHODCALLTYPE SetTechnique(D3DXHANDLE technique) override;
    D3DXHANDLE STDMETHODCALLTYPE GetCurrentTechnique() override;
    HRESULT STDMETHODCALLTYPE ValidateTechnique(D3DXHANDLE technique) override;
    HRESULT STDMETHODCALLTYPE FindNextValidTechnique(D3DXHANDLE technique, D3DXHANDLE *next) override;
    BOOL STDMETHODCALLTYPE IsParameterUsed(D3DXHANDLE parameter, D3DXHANDLE technique) override;
    HRESULT STDMETHODCALLTYPE Begin(UINT *passes, DWORD flags) override;
    HRESULT STDMETHODCALLTYPE BeginPass(UINT pass) override;
    HRESULT STDMETHODCALLTYPE CommitChanges() override;
    HRESULT STDMETHODCALLTYPE EndPass() override;
    HRESULT STDMETHODCALLTYPE End() override;
    HRESULT STDMETHODCALLTYPE GetDevice(LPDIRECT3DDEVICE9 *device) override;
    HRESULT STDMETHODCALLTYPE OnLostDevice() override;
    HRESULT STDMETHODCALLTYPE OnResetDevice() override;
    HRESULT STDMETHODCALLTYPE SetStateManager(LPD3DXEFFECTSTATEMANAGER manager) override;
    HRESULT STDMETHODCALLTYPE GetStateManager(LPD3DXEFFECTSTATEMANAGER *manager) override;
    HRESULT STDMETHODCALLTYPE BeginParameterBlock() override;
    D3DXHANDLE STDMETHODCALLTYPE EndParameterBlock() override;
    HRESULT STDMETHODCALLTYPE ApplyParameterBlock(D3DXHANDLE block) override;
    HRESULT STDMETHODCALLTYPE DeleteParameterBlock(D3DXHANDLE block) override;
    HRESULT STDMETHODCALLTYPE CloneEffect(LPDIRECT3DDEVICE9 device, ID3DXEffect **effect) override;
    HRESULT STDMETHODCALLTYPE SetRawValue(D3DXHANDLE parameter, LPCVOID data, UINT offset, UINT bytes) override;

private:
    using Value = KitEffectFile::Value;
    using Group = KitEffectFile::Group;
    struct Object { /* what the value of an object is now */
        KitKept<IUnknown> object;
        std::shared_ptr<KitD3dxBlock> text; /* one that the program set */
        bool set = false;
    };
    struct Action { /* a setting that is no plain value */
        std::unique_ptr<KitPreshader> code;
        std::vector<KitEffectProgram::Link> inputs;
        size_t parameter = KitEffectFile::NONE;
    };
    struct Span { UINT start = 0, stop = UINT(-1); }; /* the elements that go to the device */
    struct Saved { /* a value as it is at some time */
        size_t value = 0;
        std::vector<DWORD> words;
        std::vector<Object> objects;
    };
    struct Block { /* a parameter block */
        KitD3dxBlock handle{1};
        std::vector<Saved> values;
    };
    struct Change { /* stands around every change of a value */
        Change(KitEffect &of, const Value &v);
        ~Change();
        KitEffect &effect;
        const Value &value;
    };
    struct Registers final : KitD3dxRegisters { /* those from first on, before last */
        Registers(KitEffect &e, UINT from, UINT to) : effect(e), first(from), last(to) {}
        HRESULT set(bool vertex, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count) override;
        KitEffect &effect;
        const UINT first, last;
    };
    ~KitEffect();

    D3DXHANDLE handle_of(size_t place) const { return reinterpret_cast<D3DXHANDLE>(handles_->data() + place); }
    size_t place_of(D3DXHANDLE handle) const; /* NONE for a name */
    const Value *value_of(D3DXHANDLE handle) const; /* a parameter, or part of one, by its handle or name */
    const Value *numbers(D3DXHANDLE handle) const;
    const Value *object_of(D3DXHANDLE handle, D3DXPARAMETER_TYPE first, D3DXPARAMETER_TYPE last) const;
    const Group *technique_of(D3DXHANDLE handle) const;
    const Group *pass_of(D3DXHANDLE handle) const;
    D3DXHANDLE technique_handle(size_t i) const { return handle_of(file_.values.size() + i); }
    D3DXHANDLE pass_handle(size_t i) const { return handle_of(file_.values.size() + file_.techniques.size() + i); }
    D3DXHANDLE value_handle(const Value *v) const { return v ? handle_of(size_t(v - file_.values.data())) : nullptr; }
    const Value *element(const Value *v, UINT index) const;
    const Value *plain(const Value *v) const { return v->desc.Elements ? &file_.values[v->first_element] : v; } /* the first of an array */
    const Value *named(const Value *parent, LPCSTR name) const;
    bool noted(D3DXHANDLE object, size_t &first, UINT &many) const; /* the annotations of a parameter, technique or pass */
    const BYTE *shader_code(const Group &pass, DWORD operation) const;
    std::vector<KitEffectProgram *> choices(const Group &pass) const; /* every shader that it can set, by whatever index */

    HRESULT set_one(D3DXHANDLE h, D3DXPARAMETER_TYPE type, const void *value);
    HRESULT get_one(D3DXHANDLE h, D3DXPARAMETER_TYPE type, void *value) const;
    HRESULT set_row(D3DXHANDLE h, D3DXPARAMETER_TYPE type, const void *values, UINT count);
    HRESULT get_row(D3DXHANDLE h, D3DXPARAMETER_TYPE type, void *values, UINT count) const;
    HRESULT set_vectors(D3DXHANDLE h, const D3DXVECTOR4 *vectors, UINT count, bool array);
    HRESULT get_vectors(D3DXHANDLE h, D3DXVECTOR4 *vectors, UINT count, bool array) const;
    HRESULT set_matrices(D3DXHANDLE h, const D3DXMATRIX *m, const D3DXMATRIX **list, UINT count, bool array, bool turned);
    HRESULT get_matrices(D3DXHANDLE h, D3DXMATRIX *m, D3DXMATRIX **list, UINT count, bool array, bool turned) const;
    HRESULT set_text(const Value &v, LPCSTR text);
    LPCSTR text_of(const Value &v) const;
    void set_object(const Value &v, IUnknown *to);
    HRESULT copy_out(const Value &v, BYTE *&to);
    HRESULT copy_in(const Value &v, const BYTE *&from);
    HRESULT shader_object(const Value &v, IUnknown **out); /* without a reference for the caller */
    template <class Shader> HRESULT shader(D3DXHANDLE h, D3DXPARAMETER_TYPE type, Shader **out);

    /* effect_draw.cpp */
    HRESULT prepare_drawing();
    bool program(const BYTE *code, bool vertex);
    void link(ID3DXConstantTable *table, std::vector<KitEffectProgram::Link> &links, std::vector<KitEffectProgram::Sampler> *samplers) const;
    bool prepare(std::unique_ptr<KitPreshader> &to, std::vector<KitEffectProgram::Link> &links, const void *data, size_t bytes);
    bool changed(size_t value) const;
    bool changed(const std::vector<KitEffectProgram::Link> &links) const;
    void work_out(KitPreshader &code, const std::vector<KitEffectProgram::Link> &links);
    const Value *resolve(size_t setting, DWORD (&numbers)[4], bool all, bool &news);
    HRESULT send(bool vertex, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count);
    void set_constants(KitEffectProgram &p, bool all);
    HRESULT set_sampler(DWORD stage, const KitEffectFile::Setting &s, const Value *now, DWORD number);
    void set_samplers(KitEffectProgram &p, bool all);
    HRESULT set_one_sampler(DWORD stage, const Value &sampler, bool all);
    IUnknown *made_shader(KitEffectProgram &p);
    HRESULT set_shader(size_t setting, bool vertex, bool all, DWORD without);
    HRESULT set_state(size_t setting, bool all);
    HRESULT set_pass(const Group &pass, bool all, DWORD without);
    HRESULT validate(const Group &technique);
    IDirect3DStateBlock9 *saved_states(size_t technique, DWORD without);

    /* effect_fixed.cpp */
    const Value *fixed_value(size_t setting) const;
    template <size_t N, class Whole> void gather(const Group &pass, const void *members, Whole &to, DWORD index) const;
    HRESULT set_lights(const Group &pass, bool all);
    void know_lights(const Group &technique);
    HRESULT set_registers(const KitEffectFile::Setting &s, const Value &v);
    HRESULT set_fixed(size_t setting, bool all, DWORD without);

    /* effect_shared.cpp */
    void join(ID3DXEffectPool *pool);
    void leave();
    const Value *twin(const Value &v) const;
    template <class Visit> void each_object(const Value &v, Visit visit) const;
    Saved save(const Value &v) const;
    void give_back(const Value &v, const Saved &s);
    void give_back_numbers(const Value &v, const DWORD *&from);
    void copy_from(const KitEffect &other, const Value &from, const Value &to);
    std::vector<std::unique_ptr<Block>>::iterator block_of(D3DXHANDLE handle);

    IDirect3DDevice9 *device_;
    DWORD flags_;
    ULONG references_ = 1;
    KitEffectFile file_;
    std::unique_ptr<KitD3dxBlock> handles_; /* a handle is the address of a byte here: values, then techniques, then passes */
    std::vector<Object> objects_;
    LPCSTR creator_ = nullptr;
    size_t technique_ = 0;

    std::vector<size_t> top_;              /* for each value: the parameter that it is a part of */
    std::vector<unsigned long long> stamps_; /* for each parameter: when it changed */
    unsigned long long now_ = 1, sent_ = 0;
    std::vector<Span> spans_;
    std::vector<Action> actions_;          /* beside the settings of the file */
    std::map<const BYTE *, std::unique_ptr<KitEffectProgram>> programs_; /* by the place of the shader's code */

    size_t active_ = KitEffectFile::NONE, pass_ = KitEffectFile::NONE; /* between Begin and End, BeginPass and EndPass */
    KitEffectProgram *using_[2] = {};      /* the vertex and the pixel shader of the pass */
    bool fresh_[2] = {}, recording_states_ = false;
    std::map<std::pair<size_t, DWORD>, KitKept<IDirect3DStateBlock9>> blocks_; /* for a technique, with the flags of Begin */
    IDirect3DStateBlock9 *saved_ = nullptr;
    ID3DXEffectStateManager *given_manager_ = nullptr, *manager_ = nullptr;

    KitEffectPool *pool_ = nullptr;
    bool recording_ = false;               /* a parameter block */
    std::vector<Saved> before_;
    std::vector<std::unique_ptr<Block>> parameter_blocks_;
};

#endif
