/* ID3DXConstantTable: the names of a shader's constants, and setting them by name. Written for the kit from Microsoft's D3DX
 * reference, which also gives the structures that the compiler leaves in a shader (D3DXSHADER_CONSTANTTABLE and the others). */
#include "../d3d9/d3dx_math.h"
#include "constants.h"

#include <climits>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <vector>

namespace {

enum : size_t { TOO_MANY = 1 << 16 };
enum : int { TOO_DEEP = 16 };

struct Constant {
    D3DXCONSTANT_DESC desc = {};
    size_t first_element = 0, first_member = 0; /* places in the list; an array has the members of its first element */
    size_t twin = 0; /* another of the same name, for one that the shader wants in registers of two kinds */
};

struct OnDevice final : KitD3dxRegisters {
    explicit OnDevice(LPDIRECT3DDEVICE9 to) : device(to) {}
    HRESULT set(bool vertex, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count) override
    {
        const auto *floats = reinterpret_cast<const float *>(words);
        const auto *ints = reinterpret_cast<const int *>(words);
        switch (set) {
        case D3DXRS_BOOL: return vertex ? device->SetVertexShaderConstantB(index, ints, count) : device->SetPixelShaderConstantB(index, ints, count);
        case D3DXRS_INT4: return vertex ? device->SetVertexShaderConstantI(index, ints, count) : device->SetPixelShaderConstantI(index, ints, count);
        case D3DXRS_FLOAT4: return vertex ? device->SetVertexShaderConstantF(index, floats, count) : device->SetPixelShaderConstantF(index, floats, count);
        default: return D3DERR_INVALIDCALL;
        }
    }
    const LPDIRECT3DDEVICE9 device;
};

/* How a value stands in the program's data. */
enum class Kind { BOOLS, INTS, FLOATS };

class Table;
std::mutex &living_mutex = *new std::mutex;
std::map<uintptr_t, Table *> &living = *new std::map<uintptr_t, Table *>; /* by the first of their handles */

class Table final : public ID3DXConstantTable {
public:
    explicit Table(size_t bytes) : bytes_(bytes), block_(bytes + 1) {}

    ~Table()
    {
        std::lock_guard<std::mutex> hold(living_mutex);
        if (handles_ && handles_->data()) living.erase(reinterpret_cast<uintptr_t>(handles_->data()));
    }

    HRESULT fill(const void *table)
    {
        if (!block_.data()) return E_OUTOFMEMORY;
        memcpy(block_.data(), table, bytes_);
        block_.data()[bytes_] = 0; /* a text at the end always ends */
        if (!read()) return D3DXERR_INVALIDDATA;
        handles_ = std::make_unique<KitD3dxBlock>(constants_.size());
        if (!handles_->data()) return E_OUTOFMEMORY;
        memset(handles_->data(), 0, constants_.size());
        std::lock_guard<std::mutex> hold(living_mutex);
        if (!constants_.empty()) living[reinterpret_cast<uintptr_t>(handles_->data())] = this;
        return D3D_OK;
    }

private:
    bool read() /* false when it is no table */
    {
        DWORD head[7];
        if (!copy(0, head, sizeof head) || head[0] != sizeof head || head[3] > TOO_MANY) return false;
        desc_.Creator = text(head[1]), desc_.Version = head[2], desc_.Constants = head[3];
        constants_.resize(head[3]);
        for (UINT i = 0; i < head[3]; ++i) {
            struct { DWORD name; WORD set, index, count, reserved; DWORD type, value; } info;
            static_assert(sizeof info == 20);
            if (!copy(size_t(head[4]) + i * sizeof info, &info, sizeof info) || info.set > D3DXRS_SAMPLER) return false;
            Constant constant;
            D3DXCONSTANT_DESC &d = constant.desc;
            d.Name = text(info.name), d.RegisterSet = D3DXREGISTER_SET(info.set), d.RegisterIndex = info.index, d.RegisterCount = info.count;
            const size_t default_bytes = size_t(info.count) * (info.set == D3DXRS_BOOL ? 4 : 16);
            if (info.value && info.value <= bytes_ && default_bytes <= bytes_ - info.value) d.DefaultValue = block_.data() + info.value;
            if (!read_type(constant, info.type, 0)) return false;
            constants_[i] = constant;
            for (UINT j = i; j--;) {
                if (strcmp(constants_[j].desc.Name, d.Name)) continue;
                constants_[j].twin = i;
                break;
            }
        }
        return true;
    }

public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (memcmp(&iid, &IID_IUnknown, sizeof iid) && memcmp(&iid, &IID_ID3DXBuffer, sizeof iid) && memcmp(&iid, &IID_ID3DXConstantTable, sizeof iid)) return E_NOINTERFACE;
        *out = static_cast<ID3DXConstantTable *>(this);
        ++references_;
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    LPVOID STDMETHODCALLTYPE GetBufferPointer() override { return block_.data(); }
    DWORD STDMETHODCALLTYPE GetBufferSize() override { return DWORD(bytes_); }

    HRESULT STDMETHODCALLTYPE GetDesc(D3DXCONSTANTTABLE_DESC *desc) override
    {
        if (!desc) return D3DERR_INVALIDCALL;
        *desc = desc_;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetConstantDesc(D3DXHANDLE handle, D3DXCONSTANT_DESC *desc, UINT *count) override
    {
        const Constant *constant = find(handle);
        if (!constant) return D3DERR_INVALIDCALL;
        const UINT room = count ? *count : 1;
        UINT found = 0;
        for (; constant; constant = twin_of(constant)) {
            if (desc && found < room) desc[found] = constant->desc;
            ++found;
        }
        if (count) *count = found;
        return D3D_OK;
    }
    UINT STDMETHODCALLTYPE GetSamplerIndex(D3DXHANDLE handle) override
    {
        const Constant *constant = find(handle);
        return constant && constant->desc.RegisterSet == D3DXRS_SAMPLER ? constant->desc.RegisterIndex : UINT(-1);
    }
    D3DXHANDLE STDMETHODCALLTYPE GetConstant(D3DXHANDLE handle, UINT index) override
    {
        if (!handle) return index < desc_.Constants ? handle_of(index) : nullptr;
        const Constant *constant = find(handle);
        return constant && index < constant->desc.StructMembers ? handle_of(constant->first_member + index) : nullptr;
    }
    D3DXHANDLE STDMETHODCALLTYPE GetConstantByName(D3DXHANDLE handle, LPCSTR name) override
    {
        const Constant *parent = find(handle), *found = name && (parent || !handle) ? named(parent, name) : nullptr;
        return found ? handle_of(size_t(found - constants_.data())) : nullptr;
    }
    D3DXHANDLE STDMETHODCALLTYPE GetConstantElement(D3DXHANDLE handle, UINT index) override
    {
        const Constant *constant = find(handle), *found = constant ? element(constant, index) : nullptr;
        return found ? handle_of(size_t(found - constants_.data())) : nullptr;
    }

    HRESULT STDMETHODCALLTYPE SetDefaults(LPDIRECT3DDEVICE9 device) override
    {
        if (!device) return D3DERR_INVALIDCALL;
        OnDevice to(device);
        HRESULT result = D3D_OK;
        for (UINT i = 0; i < desc_.Constants; ++i) {
            const D3DXCONSTANT_DESC &d = constants_[i].desc;
            if (!d.DefaultValue || d.RegisterSet == D3DXRS_SAMPLER) continue;
            std::vector<DWORD> words(size_t(d.RegisterCount) * (d.RegisterSet == D3DXRS_BOOL ? 1 : 4)); /* the table's own may lie at any place */
            memcpy(words.data(), d.DefaultValue, words.size() * 4);
            const HRESULT hr = send(to, d.RegisterSet, d.RegisterIndex, words.data(), d.RegisterCount);
            if (FAILED(hr)) result = hr;
        }
        return result;
    }
    HRESULT STDMETHODCALLTYPE SetValue(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, LPCVOID data, UINT bytes) override
    {
        if (Table *other = other_with(handle)) return other->SetValue(device, handle, data, bytes);
        const Constant *constant = find(handle);
        if (!device || !constant || !data || bytes < constant->desc.Bytes || constant->desc.Class == D3DXPC_OBJECT) return D3DERR_INVALIDCALL;
        OnDevice to(device);
        HRESULT result = D3D_OK;
        for (; constant; constant = twin_of(constant)) {
            const HRESULT hr = set_value(to, *constant, static_cast<const BYTE *>(data));
            if (FAILED(hr)) result = hr;
        }
        return result;
    }
    HRESULT STDMETHODCALLTYPE SetBool(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, BOOL value) override { return set_row(device, handle, Kind::BOOLS, &value, 1); }
    HRESULT STDMETHODCALLTYPE SetBoolArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const BOOL *values, UINT count) override { return set_row(device, handle, Kind::BOOLS, values, count); }
    HRESULT STDMETHODCALLTYPE SetInt(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, INT value) override { return set_row(device, handle, Kind::INTS, &value, 1); }
    HRESULT STDMETHODCALLTYPE SetIntArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const INT *values, UINT count) override { return set_row(device, handle, Kind::INTS, values, count); }
    HRESULT STDMETHODCALLTYPE SetFloat(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, FLOAT value) override { return set_row(device, handle, Kind::FLOATS, &value, 1); }
    HRESULT STDMETHODCALLTYPE SetFloatArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const FLOAT *values, UINT count) override { return set_row(device, handle, Kind::FLOATS, values, count); }

    HRESULT STDMETHODCALLTYPE SetVector(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXVECTOR4 *vector) override { return SetVectorArray(device, handle, vector, 1); }
    HRESULT STDMETHODCALLTYPE SetVectorArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXVECTOR4 *vectors, UINT count) override
    {
        if (Table *other = other_with(handle)) return other->SetVectorArray(device, handle, vectors, count);
        const Constant *constant = numbers(device, handle);
        if (!constant || (!vectors && count)) return D3DERR_INVALIDCALL;
        const UINT rows = constant->desc.Rows;
        return set_all(device, constant, count / rows + (count % rows != 0), Kind::FLOATS, [&](UINT e, UINT row, UINT column) {
            const size_t at = size_t(e) * rows + row;
            return at < count ? word(&vectors[at].x + column) : 0;
        });
    }
    HRESULT STDMETHODCALLTYPE SetMatrix(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX *matrix) override { return set_matrices(device, handle, matrix, nullptr, 1, false); }
    HRESULT STDMETHODCALLTYPE SetMatrixArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX *matrices, UINT count) override
        { return set_matrices(device, handle, matrices, nullptr, count, false); }
    HRESULT STDMETHODCALLTYPE SetMatrixPointerArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX **matrices, UINT count) override
        { return set_matrices(device, handle, nullptr, matrices, count, false); }
    HRESULT STDMETHODCALLTYPE SetMatrixTranspose(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX *matrix) override { return set_matrices(device, handle, matrix, nullptr, 1, true); }
    HRESULT STDMETHODCALLTYPE SetMatrixTransposeArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX *matrices, UINT count) override
        { return set_matrices(device, handle, matrices, nullptr, count, true); }
    HRESULT STDMETHODCALLTYPE SetMatrixTransposePointerArray(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX **matrices, UINT count) override
        { return set_matrices(device, handle, nullptr, matrices, count, true); }

    HRESULT send_one(D3DXHANDLE handle, const void *data, size_t bytes, KitD3dxRegisters &to) /* without others of its name */
    {
        const Constant *constant = find(handle);
        if (!constant || bytes < constant->desc.Bytes) return D3DERR_INVALIDCALL;
        return set_value(to, *constant, static_cast<const BYTE *>(data));
    }

private:
    /* -- Reading ---------------------------------------------------------------------------------------------------- */

    bool copy(size_t at, void *to, size_t size) const
    {
        if (at > bytes_ || size > bytes_ - at) return false;
        memcpy(to, block_.data() + at, size);
        return true;
    }
    LPCSTR text(size_t at) const { return reinterpret_cast<LPCSTR>(block_.data() + (at < bytes_ ? at : bytes_)); }

    static UINT registers_of(const D3DXCONSTANT_DESC &d) /* of one element that is no structure */
    {
        if (d.RegisterSet == D3DXRS_BOOL) return d.Rows * d.Columns;
        return d.Class == D3DXPC_MATRIX_ROWS ? d.Rows : d.Class == D3DXPC_MATRIX_COLUMNS ? d.Columns : 1;
    }
    /* The part of a constant that starts so many registers in: optimised shaders have fewer registers than the type needs. */
    static void part_of(const D3DXCONSTANT_DESC &whole, UINT skipped, UINT needed, D3DXCONSTANT_DESC &part)
    {
        const UINT left = whole.RegisterCount > skipped ? whole.RegisterCount - skipped : 0;
        part.RegisterSet = whole.RegisterSet, part.RegisterIndex = whole.RegisterIndex + skipped, part.RegisterCount = needed < left ? needed : left;
        if (whole.DefaultValue && left) part.DefaultValue = static_cast<const BYTE *>(whole.DefaultValue) + size_t(skipped) * (whole.RegisterSet == D3DXRS_BOOL ? 4 : 16);
    }
    /* Fills in the type that stands at this place, and adds the elements and members behind the others. The description has its
     * name and registers already. Sets how many registers one element needs. */
    bool read_type(Constant &constant, size_t at, int depth, UINT *registers = nullptr)
    {
        struct { WORD kind, type, rows, columns, elements, members; DWORD member_list; } info;
        static_assert(sizeof info == 16);
        if (depth > TOO_DEEP || !copy(at, &info, sizeof info) || info.kind > D3DXPC_STRUCT) return false;
        D3DXCONSTANT_DESC &d = constant.desc;
        d.Class = D3DXPARAMETER_CLASS(info.kind), d.Type = D3DXPARAMETER_TYPE(info.type);
        d.Rows = info.rows ? info.rows : 1, d.Columns = info.columns ? info.columns : 1, d.Elements = info.elements ? info.elements : 1;
        d.StructMembers = info.kind == D3DXPC_STRUCT ? info.members : 0;
        if (d.Rows > 4 && info.kind != D3DXPC_STRUCT) return false;
        if (d.Columns > 4 && info.kind != D3DXPC_STRUCT) return false;
        if (d.Elements > 1) {
            const size_t first = constants_.size();
            if (first + d.Elements > TOO_MANY) return false;
            constants_.resize(first + d.Elements);
            UINT each = 0;
            for (UINT i = 0; i < d.Elements; ++i) {
                Constant one;
                one.desc.Name = d.Name;
                part_of(d, i * each, UINT(-1), one.desc);
                if (!read_one(one, info.member_list, d, depth, each)) return false;
                if (one.desc.RegisterCount > each) one.desc.RegisterCount = each;
                constants_[first + i] = one;
            }
            constant.first_element = first, constant.first_member = constants_[first].first_member;
            d.Bytes = constants_[first].desc.Bytes * d.Elements;
            if (registers) *registers = each * d.Elements;
            return true;
        }
        UINT each = 0;
        const D3DXCONSTANT_DESC type = d;
        if (!read_one(constant, info.member_list, type, depth, each)) return false;
        if (registers) *registers = each;
        return true;
    }
    bool read_one(Constant &one, size_t member_list, const D3DXCONSTANT_DESC &type, int depth, UINT &registers)
    {
        D3DXCONSTANT_DESC &d = one.desc;
        d.Class = type.Class, d.Type = type.Type, d.Rows = type.Rows, d.Columns = type.Columns, d.Elements = 1, d.StructMembers = type.StructMembers;
        if (d.Class != D3DXPC_STRUCT) {
            registers = registers_of(d), d.Bytes = d.Class == D3DXPC_OBJECT ? 4 : d.Rows * d.Columns * 4;
            return true;
        }
        const size_t first = constants_.size();
        if (first + d.StructMembers > TOO_MANY) return false;
        constants_.resize(first + d.StructMembers);
        one.first_member = first, registers = 0, d.Bytes = 0;
        for (UINT i = 0; i < d.StructMembers; ++i) {
            DWORD info[2]; /* its name and its type */
            if (!copy(member_list + i * sizeof info, info, sizeof info)) return false;
            Constant member;
            member.desc.Name = text(info[0]);
            part_of(d, registers, UINT(-1), member.desc);
            UINT needed = 0;
            if (!read_type(member, info[1], depth + 1, &needed)) return false;
            if (member.desc.RegisterCount > needed) member.desc.RegisterCount = needed;
            constants_[first + i] = member, registers += needed, d.Bytes += member.desc.Bytes;
        }
        return true;
    }

    /* -- Finding ---------------------------------------------------------------------------------------------------- */

    /* A handle is the address of a byte that belongs to the constant, and holds an empty text. */
    D3DXHANDLE handle_of(size_t place) const { return reinterpret_cast<D3DXHANDLE>(handles_->data() + place); }
    const Constant *find(D3DXHANDLE handle) const
    {
        if (!handle) return nullptr;
        const size_t place = size_t(reinterpret_cast<uintptr_t>(handle) - reinterpret_cast<uintptr_t>(handles_->data()));
        return place < constants_.size() ? &constants_[place] : named(nullptr, handle);
    }
    /* A handle stands for its constant whichever table it is given to: the space simulator Orbiter sets those of its pixel
     * shaders through the tables of the vertex shaders, and they reach the pixel shader's registers. */
    Table *other_with(D3DXHANDLE handle) const
    {
        const auto at = reinterpret_cast<uintptr_t>(handle), own = reinterpret_cast<uintptr_t>(handles_->data());
        if (!handle || at - own < constants_.size()) return nullptr;
        std::lock_guard<std::mutex> hold(living_mutex);
        auto next = living.upper_bound(at);
        if (next == living.begin()) return nullptr;
        Table *other = std::prev(next)->second;
        return at - std::prev(next)->first < other->constants_.size() ? other : nullptr;
    }
    const Constant *twin_of(const Constant *constant) const { return constant->twin ? &constants_[constant->twin] : nullptr; }
    const Constant *element(const Constant *constant, UINT index) const
    {
        if (index >= constant->desc.Elements) return nullptr;
        return constant->desc.Elements > 1 ? &constants_[constant->first_element + index] : constant;
    }
    /* "name", "name[2]", "name.member" and longer ones. */
    const Constant *named(const Constant *parent, LPCSTR name) const
    {
        const size_t first = parent ? parent->first_member : 0, count = parent ? parent->desc.StructMembers : desc_.Constants;
        for (size_t i = first; i < first + count; ++i) if (!strcmp(constants_[i].desc.Name, name)) return &constants_[i];
        const size_t length = strcspn(name, ".[");
        if (!name[length] || !length) return nullptr;
        for (size_t i = first; i < first + count; ++i) {
            const Constant *found = &constants_[i];
            if (strncmp(found->desc.Name, name, length) || found->desc.Name[length]) continue;
            for (LPCSTR rest = name + length; found; ) {
                if (!*rest) return found;
                if (*rest == '.') return named(found, rest + 1);
                if (*rest != '[') return nullptr;
                UINT index = 0;
                for (++rest; *rest >= '0' && *rest <= '9' && index < TOO_MANY; ++rest) index = index * 10 + UINT(*rest - '0');
                if (*rest++ != ']') return nullptr;
                found = element(found, index);
            }
        }
        return nullptr;
    }
    const Constant *numbers(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle) const
    {
        const Constant *constant = device ? find(handle) : nullptr;
        return constant && constant->desc.Class <= D3DXPC_MATRIX_COLUMNS ? constant : nullptr;
    }

    /* -- Setting ---------------------------------------------------------------------------------------------------- */

    static DWORD word(const void *from)
    {
        DWORD bits;
        memcpy(&bits, from, 4);
        return bits;
    }
    /* A number of the program's, first as the shader's type has it, then as the register holds it. */
    static DWORD converted(DWORD bits, Kind from, D3DXPARAMETER_TYPE type, D3DXREGISTER_SET set)
    {
        float number;
        if (from == Kind::FLOATS) memcpy(&number, &bits, 4);
        else number = from == Kind::BOOLS ? float(bits != 0) : float(INT(bits));
        if (type == D3DXPT_BOOL) number = number != 0;
        if (set == D3DXRS_BOOL) return number != 0;
        if (type == D3DXPT_INT || set == D3DXRS_INT4) {
            const INT whole = from == Kind::INTS && type != D3DXPT_BOOL ? INT(bits) : number >= 2147483648.f ? INT_MAX : number > -2147483648.f ? INT(number) : INT_MIN;
            if (set == D3DXRS_INT4) return DWORD(whole);
            number = float(whole);
        }
        return word(&number);
    }
    HRESULT send(KitD3dxRegisters &to, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count) const
    {
        return count ? to.set(desc_.Version >> 16 == 0xfffe, set, index, words, count) : D3D_OK;
    }
    /* Sets the first elements. from(element, row, column) gives the program's number, or 0 where it gave none. */
    template <class From> HRESULT set(KitD3dxRegisters &to, const D3DXCONSTANT_DESC &d, UINT elements, Kind kind, From from) const
    {
        if (elements > d.Elements) elements = d.Elements;
        const UINT each = registers_of(d);
        const UINT count = each * elements < d.RegisterCount ? each * elements : d.RegisterCount;
        const bool columns = d.Class == D3DXPC_MATRIX_COLUMNS;
        const UINT width = columns ? d.Rows : d.Columns, step = d.RegisterSet == D3DXRS_BOOL ? 1 : 4;
        std::vector<DWORD> words(size_t(count) * step);
        for (size_t at = 0; at < words.size(); ++at) {
            const UINT number = UINT(at % (size_t(each) * step)), line = number / (step == 1 ? width : 4), place = number % (step == 1 ? width : 4);
            if (place >= width) continue;
            const UINT e = UINT(at / (size_t(each) * step));
            words[at] = converted(columns ? from(e, place, line) : from(e, line, place), kind, d.Type, d.RegisterSet);
        }
        return send(to, d.RegisterSet, d.RegisterIndex, words.data(), count);
    }
    template <class From> HRESULT set_all(LPDIRECT3DDEVICE9 device, const Constant *constant, UINT elements, Kind kind, From from) const
    {
        OnDevice to(device);
        HRESULT result = D3D_OK;
        for (; constant; constant = twin_of(constant)) {
            const HRESULT hr = set(to, constant->desc, elements, kind, from);
            if (FAILED(hr)) result = hr;
        }
        return result;
    }
    HRESULT set_row(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, Kind kind, const void *values, UINT count)
    {
        if (Table *other = other_with(handle)) return other->set_row(device, handle, kind, values, count);
        const Constant *constant = numbers(device, handle);
        if (!constant || (!values && count)) return D3DERR_INVALIDCALL;
        const UINT each = constant->desc.Rows * constant->desc.Columns, columns = constant->desc.Columns;
        return set_all(device, constant, count / each + (count % each != 0), kind, [&](UINT e, UINT row, UINT column) {
            const size_t at = size_t(e) * each + row * columns + column;
            return at < count ? word(static_cast<const BYTE *>(values) + at * 4) : 0;
        });
    }
    HRESULT set_matrices(LPDIRECT3DDEVICE9 device, D3DXHANDLE handle, const D3DXMATRIX *matrices, const D3DXMATRIX **pointers, UINT count, bool turned)
    {
        if (Table *other = other_with(handle)) return other->set_matrices(device, handle, matrices, pointers, count, turned);
        const Constant *constant = numbers(device, handle);
        if (!constant || constant->desc.Class < D3DXPC_MATRIX_ROWS || (!matrices && !pointers && count)) return D3DERR_INVALIDCALL;
        return set_all(device, constant, count, Kind::FLOATS, [&](UINT e, UINT row, UINT column) {
            const D3DXMATRIX *matrix = pointers ? pointers[e] : matrices + e;
            return !matrix ? 0 : word(turned ? &matrix->m[column][row] : &matrix->m[row][column]);
        });
    }
    HRESULT set_value(KitD3dxRegisters &to, const Constant &constant, const BYTE *data)
    {
        const D3DXCONSTANT_DESC &d = constant.desc;
        if (d.Class == D3DXPC_OBJECT) return D3D_OK; /* a member of a structure that has no numbers */
        HRESULT result = D3D_OK;
        if (d.Class == D3DXPC_STRUCT) {
            const bool array = d.Elements > 1;
            const size_t first = array ? constant.first_element : constant.first_member;
            for (size_t i = first; i < first + (array ? d.Elements : d.StructMembers); ++i) {
                const HRESULT hr = set_value(to, constants_[i], data);
                if (FAILED(hr)) result = hr;
                data += constants_[i].desc.Bytes;
            }
            return result;
        }
        return set(to, d, d.Elements, d.Type == D3DXPT_BOOL ? Kind::BOOLS : d.Type == D3DXPT_INT ? Kind::INTS : Kind::FLOATS,
                   [&](UINT e, UINT row, UINT column) { return word(data + ((size_t(e) * d.Rows + row) * d.Columns + column) * 4); });
    }

    size_t bytes_;
    KitD3dxBlock block_;
    std::unique_ptr<KitD3dxBlock> handles_;
    D3DXCONSTANTTABLE_DESC desc_ = {};
    std::vector<Constant> constants_; /* the shader's own first, then elements and members */
    ULONG references_ = 1;
};

} // namespace

HRESULT kit_d3dx_constant_table(const void *table, size_t bytes, ID3DXConstantTable **out)
{
    if (!out) return D3DERR_INVALIDCALL;
    *out = nullptr;
    if (!table || bytes > UINT_MAX) return D3DERR_INVALIDCALL;
    Table *made = new (std::nothrow) Table(bytes);
    const HRESULT hr = made ? made->fill(table) : E_OUTOFMEMORY;
    if (FAILED(hr)) return delete made, hr;
    *out = made;
    return D3D_OK;
}

HRESULT kit_d3dx_send_constant(ID3DXConstantTable *table, D3DXHANDLE constant, const void *data, size_t bytes, KitD3dxRegisters &to)
{
    return static_cast<Table *>(table)->send_one(constant, data, bytes, to);
}

HRESULT WINAPI D3DXGetShaderConstantTableEx(const DWORD *function, DWORD, LPD3DXCONSTANTTABLE *out)
{
    if (!out) return D3DERR_INVALIDCALL;
    *out = nullptr;
    LPCVOID table = nullptr;
    UINT bytes = 0;
    const HRESULT hr = D3DXFindShaderComment(function, MAKEFOURCC('C', 'T', 'A', 'B'), &table, &bytes);
    if (FAILED(hr)) return hr;
    return hr == S_OK ? kit_d3dx_constant_table(table, bytes, out) : D3DXERR_INVALIDDATA;
}
HRESULT WINAPI D3DXGetShaderConstantTable(const DWORD *function, LPD3DXCONSTANTTABLE *out) { return D3DXGetShaderConstantTableEx(function, 0, out); }
