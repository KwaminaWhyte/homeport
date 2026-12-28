// Guest variant and BSTR machinery for the COM bridge.
#include "bridge.h"
#include "com_guest.h"

#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// From ole_extra.cpp
uint32_t ole_resolve_lcid(uint32_t lcid);
HRESULT ole_decimal_copy(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, uint8_t out[16]);
HRESULT ole_decimal_from_i64(int64_t value, uint8_t out[16]);
HRESULT ole_decimal_from_u64(uint64_t value, uint8_t out[16]);
HRESULT ole_decimal_from_real(double value, uint8_t out[16]);
HRESULT ole_decimal_from_currency(int64_t value, uint8_t out[16]);
HRESULT ole_decimal_from_string(const std::u16string &text, uint32_t lcid, uint8_t out[16]);
HRESULT ole_decimal_to_integer(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, unsigned bits, bool is_signed, uint8_t *out);
HRESULT ole_decimal_to_double(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, double *out);
HRESULT ole_decimal_to_currency(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, uint8_t *out);
std::string ole_decimal_to_string(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, uint32_t lcid);
HRESULT ole_date_from_string(const std::u16string &text, uint32_t lcid, double *out);
HRESULT ole_date_to_string(double date, uint32_t lcid, std::string *out);
bool ole_guest_readable(uint32_t at, uint32_t bytes);
bool ole_guest_call_method(uint32_t object, unsigned slot, const uint32_t *args, int count, uint32_t *result);
HRESULT ole_dispatch_default_value(uint32_t pdisp, uint32_t lcid, uint32_t result_addr);
// From bridge_ole.cpp
HRESULT ole_safe_array_destroy(uint32_t psa);
HRESULT ole_safe_array_copy(uint32_t psa, uint32_t *out);
HRESULT ole_safe_array_vector_ui1(uint32_t psa, const uint8_t **bytes, uint32_t *count);
uint32_t ole_safe_array_from_guest_bytes_ui1(uint32_t guest_bytes, uint32_t count);

namespace {

const HRESULT DISP_E_TYPEMISMATCH = static_cast<HRESULT>(0x80020005u);
const HRESULT DISP_E_BADVARTYPE = static_cast<HRESULT>(0x80020008u);
const HRESULT DISP_E_OVERFLOW = static_cast<HRESULT>(0x8002000Au);
const HRESULT DISP_E_BADINDEX = static_cast<HRESULT>(0x8002000Bu);
const HRESULT DISP_E_ARRAYISLOCKED = static_cast<HRESULT>(0x8002000Du);

enum : uint16_t {
    VT_EMPTY = 0, VT_NULL = 1, VT_I2 = 2, VT_I4 = 3, VT_R4 = 4, VT_R8 = 5, VT_CY = 6, VT_DATE = 7,
    VT_BSTR = 8, VT_DISPATCH = 9, VT_ERROR = 10, VT_BOOL = 11, VT_VARIANT = 12, VT_UNKNOWN = 13,
    VT_DECIMAL = 14, VT_I1 = 16, VT_UI1 = 17, VT_UI2 = 18, VT_UI4 = 19, VT_I8 = 20, VT_UI8 = 21,
    VT_INT = 22, VT_UINT = 23, VT_RECORD = 36, VT_CLSID = 72,
};
enum : uint16_t {
    VT_VECTOR = 0x1000, VT_ARRAY = 0x2000, VT_BYREF = 0x4000, VT_RESERVED = 0x8000,
    VT_TYPEMASK = 0x0fff,
};
enum : uint16_t {
    FADF_AUTO = 0x0001, FADF_STATIC = 0x0002, FADF_EMBEDDED = 0x0004, FADF_FIXEDSIZE = 0x0010,
    FADF_RECORD = 0x0020, FADF_HAVEIID = 0x0040, FADF_HAVEVARTYPE = 0x0080, FADF_BSTR = 0x0100,
    FADF_UNKNOWN = 0x0200, FADF_DISPATCH = 0x0400, FADF_VARIANT = 0x0800,
};
enum : uint16_t { VARIANT_ALPHABOOL = 0x02, VARIANT_LOCALBOOL = 0x10 };

static void zero_guest(uint32_t at, size_t n)
{
    if (at && n) std::memset(&M8(at), 0, n);
}
static float read_f32(uint32_t at)
{
    float v;
    std::memcpy(&v, &M8(at), sizeof v);
    return v;
}
static double read_f64(uint32_t at)
{
    double v;
    std::memcpy(&v, &M8(at), sizeof v);
    return v;
}
static void put_f32(uint8_t *out, float v) { std::memcpy(out, &v, sizeof v); }
static void put_f64(uint8_t *out, double v) { std::memcpy(out, &v, sizeof v); }
static void put_int(uint8_t *out, unsigned bytes, uint64_t value)
{
    for (unsigned i = 0; i < bytes; ++i) out[i] = static_cast<uint8_t>(value >> (8 * i));
}

// Guest BSTRs live in the program's heap; the byte count sits in the four bytes before the text.
static uint32_t allocate_bstr(uint32_t text, uint32_t length)
{
    if (length > 0x1ffffffeu) return 0;
    uint32_t bytes = length * 2, base = guest_alloc(4 + bytes + 2);
    if (!base) return 0;
    M32(base) = bytes;
    uint32_t out = base + 4;
    if (text) {
        for (uint32_t i = 0; i < length; ++i) M16(out + i * 2) = M16(text + i * 2);
    }
    M16(out + length * 2) = 0;
    return out;
}
static uint32_t allocate_bstr_wide(const std::u16string &text)
{
    if (text.size() > 0x1ffffffeu) return 0;
    uint32_t bytes = static_cast<uint32_t>(text.size()) * 2, base = guest_alloc(4 + bytes + 2);
    if (!base) return 0;
    M32(base) = bytes;
    uint32_t out = base + 4;
    for (size_t i = 0; i < text.size(); ++i) M16(out + static_cast<uint32_t>(i) * 2) = static_cast<uint16_t>(text[i]);
    M16(out + bytes) = 0;
    return out;
}
static uint32_t allocate_bstr_bytes(const uint8_t *bytes, uint32_t count)
{
    if (count > 0x1ffffffeu) return 0;
    uint32_t base = guest_alloc(4 + count + 2);
    if (!base) return 0;
    M32(base) = count;
    uint32_t out = base + 4;
    if (bytes && count) std::memcpy(&M8(out), bytes, count);
    M8(out + count) = 0;
    M8(out + count + 1) = 0;
    return out;
}
static void append_ascii(std::u16string &text, const std::string &ascii)
{
    for (char ch : ascii) text += static_cast<char16_t>(static_cast<unsigned char>(ch));
}
static std::u16string bstr_text(uint32_t bstr)
{
    std::u16string out;
    if (bstr < 4) return out;
    uint32_t bytes = M32(bstr - 4), n = bytes / 2;
    out.resize(n);
    for (uint32_t i = 0; i < n; ++i) out[i] = static_cast<char16_t>(M16(bstr + i * 2));
    return out;
}
static uint32_t bstr_clone(uint32_t bstr)
{
    if (!bstr) return 0;
    return allocate_bstr(bstr, M32(bstr - 4) / 2);
}
static void bstr_free(uint32_t bstr)
{
    if (bstr >= 4) guest_free(bstr - 4);
}

// COM methods on an interface the program holds: the vtable entries lead either to guest code or to a bridge table.
static bool guest_call_slot(uint32_t object, unsigned slot, uint32_t *result)
{
    return object && com_guest_call(object, slot, nullptr, 0, result);
}
static bool guest_addref(uint32_t object) { return !object || guest_call_slot(object, 1, nullptr); }
static bool guest_release(uint32_t object) { return !object || guest_call_slot(object, 2, nullptr); }

static bool valid_variant_type(uint16_t vt)
{
    uint16_t flags = vt & 0xf000, base = vt & VT_TYPEMASK;
    if (flags & ~(VT_ARRAY | VT_BYREF)) return false;
    if (base == 15) return false;
    if (base >= 24 && base != VT_RECORD && base != VT_CLSID) return false;
    if ((flags & (VT_ARRAY | VT_BYREF)) && base <= VT_NULL) return false;
    return true;
}
static HRESULT variant_clear(uint32_t v);
static HRESULT variant_copy(uint32_t dest, uint32_t src);
static HRESULT variant_copy_ind(uint32_t dest, uint32_t src);

// Variant coercion helpers.
struct ParsedNumber {
    bool ok = false, exact_integer = false, negative = false, big = false;
    uint64_t magnitude = 0;
    double approx = 0;
};

static ParsedNumber parse_number(const std::u16string &raw)
{
    ParsedNumber out;
    size_t begin = 0, end = raw.size();
    auto space = [](char16_t ch) { return ch == u' ' || ch == u'\t' || ch == u'\r' || ch == u'\n'; };
    while (begin < end && space(raw[begin])) ++begin;
    while (end > begin && space(raw[end - 1])) --end;
    if (begin == end) return out;
    size_t i = begin;
    bool negative = false;
    if (raw[i] == u'+' || raw[i] == u'-') { negative = raw[i] == u'-'; ++i; }
    bool any_digit = false, has_dot = false, has_exp = false;
    uint64_t magnitude = 0;
    bool big = false;
    double approx = 0;
    int fraction_digits = 0, exponent = 0;
    for (; i < end; ++i) {
        char16_t ch = raw[i];
        if (ch >= u'0' && ch <= u'9') {
            any_digit = true;
            unsigned digit = static_cast<unsigned>(ch - u'0');
            approx = approx * 10.0 + digit;
            if (has_dot) ++fraction_digits;
            if (!big) {
                if (magnitude > (UINT64_MAX - digit) / 10) big = true;
                else magnitude = magnitude * 10 + digit;
            }
        } else if (ch == u'.' && !has_dot && !has_exp) {
            has_dot = true;
        } else if ((ch == u'e' || ch == u'E') && !has_exp && any_digit) {
            has_exp = true;
            size_t j = i + 1;
            bool eneg = false;
            if (j < end && (raw[j] == u'+' || raw[j] == u'-')) { eneg = raw[j] == u'-'; ++j; }
            if (j == end || raw[j] < u'0' || raw[j] > u'9') return ParsedNumber{};
            int exp_value = 0;
            for (; j < end && raw[j] >= u'0' && raw[j] <= u'9'; ++j) {
                if (exp_value < 100000) exp_value = exp_value * 10 + static_cast<int>(raw[j] - u'0');
            }
            if (j != end) return ParsedNumber{};
            exponent = eneg ? -exp_value : exp_value;
            i = end;
        } else {
            return ParsedNumber{};
        }
    }
    if (!any_digit) return ParsedNumber{};
    out.ok = true;
    out.negative = negative;
    if (!has_dot && !has_exp && !big) {
        out.exact_integer = true;
        out.magnitude = magnitude;
        out.approx = (negative ? -1.0 : 1.0) * static_cast<double>(magnitude);
        return out;
    }
    out.big = big;
    double value = approx;
    int power = exponent - fraction_digits;
    if (power > 400) value = value == 0 ? 0 : HUGE_VAL;
    else if (power < -400) value = 0;
    else if (power > 0) for (int k = 0; k < power; ++k) value *= 10.0;
    else for (int k = 0; k < -power; ++k) value /= 10.0;
    out.approx = negative ? -value : value;
    return out;
}

static double round_half_even(double d)
{
    if (!std::isfinite(d)) return d;
    double floor_value = std::floor(d), fraction = d - floor_value;
    if (fraction > 0.5) return floor_value + 1.0;
    if (fraction < 0.5) return floor_value;
    return std::fmod(std::fabs(floor_value), 2.0) == 0.0 ? floor_value : floor_value + 1.0;
}

static bool fits_signed(int64_t value, unsigned bits)
{
    if (bits >= 64) return true;
    int64_t limit = int64_t{1} << (bits - 1);
    return value >= -limit && value < limit;
}
static bool fits_unsigned(uint64_t value, unsigned bits)
{
    return bits >= 64 || value < (uint64_t{1} << bits);
}

static HRESULT real_to_int(double d, bool sign, unsigned bits, uint8_t *out)
{
    if (!std::isfinite(d)) return DISP_E_OVERFLOW;
    double min_value = sign ? -std::ldexp(1.0, static_cast<int>(bits) - 1) : 0.0;
    double max_value = sign ? std::ldexp(1.0, static_cast<int>(bits) - 1) : std::ldexp(1.0, static_cast<int>(bits));
    if (d < min_value - 0.5 || d >= max_value + 0.5) return DISP_E_OVERFLOW;
    double rounded = round_half_even(d);
    if (rounded < min_value || rounded >= max_value) return DISP_E_OVERFLOW;
    if (sign) {
        int64_t value = static_cast<int64_t>(rounded);
        put_int(out, (bits + 7) / 8, static_cast<uint64_t>(value));
    } else {
        uint64_t value = static_cast<uint64_t>(rounded);
        put_int(out, (bits + 7) / 8, value);
    }
    return S_OK;
}

struct VValue {
    enum Kind { Empty, Null, Signed, Unsigned, Real, Bool, Currency, String, Decimal, Object, Array, Unsupported } kind = Unsupported;
    int64_t sx = 0;
    uint64_t ux = 0;
    double real = 0;
    std::u16string text;
    uint32_t ptr = 0;
    uint16_t array_vt = 0;
    uint16_t source_vt = 0;
    bool source_error = false;
    uint64_t dec_lo = 0;
    uint32_t dec_hi = 0;
    uint8_t dec_scale = 0;
    bool dec_negative = false;
};

static HRESULT read_decimal_at(uint32_t at, VValue &v)
{
    v.kind = VValue::Decimal;
    v.dec_scale = M8(at + 2);
    v.dec_negative = (M8(at + 3) & 0x80) != 0;
    v.dec_hi = M32(at + 4);
    v.dec_lo = M64(at + 8);
    return v.dec_scale > 28 ? DISP_E_BADVARTYPE : S_OK;
}

static HRESULT read_value_at(uint16_t base, uint32_t at, VValue &v)
{
    switch (base) {
    case VT_I1: v.kind = VValue::Signed; v.sx = static_cast<int8_t>(M8(at)); return S_OK;
    case VT_I2: v.kind = VValue::Signed; v.sx = static_cast<int16_t>(M16(at)); return S_OK;
    case VT_I4: case VT_INT: v.kind = VValue::Signed; v.sx = static_cast<int32_t>(M32(at)); return S_OK;
    case VT_I8: v.kind = VValue::Signed; v.sx = static_cast<int64_t>(M64(at)); return S_OK;
    case VT_UI1: v.kind = VValue::Unsigned; v.ux = M8(at); return S_OK;
    case VT_UI2: v.kind = VValue::Unsigned; v.ux = M16(at); return S_OK;
    case VT_UI4: case VT_UINT: v.kind = VValue::Unsigned; v.ux = M32(at); return S_OK;
    case VT_UI8: v.kind = VValue::Unsigned; v.ux = M64(at); return S_OK;
    case VT_R4: v.kind = VValue::Real; v.real = read_f32(at); return S_OK;
    case VT_R8: case VT_DATE: v.kind = VValue::Real; v.real = read_f64(at); return S_OK;
    case VT_CY: v.kind = VValue::Currency; v.sx = static_cast<int64_t>(M64(at)); return S_OK;
    case VT_BOOL: v.kind = VValue::Bool; v.sx = M16(at) ? -1 : 0; return S_OK;
    case VT_BSTR: v.kind = VValue::String; v.text = bstr_text(M32(at)); return S_OK;
    case VT_DISPATCH: case VT_UNKNOWN: v.kind = VValue::Object; v.ptr = M32(at); return S_OK;
    case VT_ERROR: v.kind = VValue::Unsupported; v.source_error = true; return S_OK;
    default: v.kind = VValue::Unsupported; return S_OK;
    }
}

static HRESULT read_value(uint32_t addr, VValue &v, int depth = 0)
{
    if (!addr) return E_INVALIDARG;
    uint16_t vt = M16(addr);
    v.source_vt = vt;
    if (!valid_variant_type(vt)) return DISP_E_BADVARTYPE;
    uint16_t flags = vt & 0xf000, base = vt & VT_TYPEMASK;
    if (base == VT_ERROR) v.source_error = true;
    if (flags & VT_BYREF) {
        if (depth > 4) return E_INVALIDARG;
        uint32_t ptr = M32(addr + 8);
        if (!ptr) return base == VT_VARIANT ? E_INVALIDARG : DISP_E_TYPEMISMATCH;
        if (flags & VT_ARRAY) {
            v.kind = VValue::Array;
            v.array_vt = base;
            v.ptr = M32(ptr);
            return S_OK;
        }
        if (base == VT_VARIANT) return read_value(ptr, v, depth + 1);
        if (base == VT_DECIMAL) return read_decimal_at(ptr, v);
        return read_value_at(base, ptr, v);
    }
    if (flags & VT_ARRAY) {
        v.kind = VValue::Array;
        v.array_vt = base;
        v.ptr = M32(addr + 8);
        return S_OK;
    }
    if (flags) return DISP_E_BADVARTYPE;
    if (base == VT_EMPTY) { v.kind = VValue::Empty; return S_OK; }
    if (base == VT_NULL) { v.kind = VValue::Null; return S_OK; }
    if (base == VT_DECIMAL) return read_decimal_at(addr, v);
    return read_value_at(base, addr + 8, v);
}

static std::string format_real(double d, int digits)
{
    char buffer[128];
    std::snprintf(buffer, sizeof buffer, "%.*G", digits, d);
    std::string out = buffer;
    char *e = std::strchr(buffer, 'E');
    if (e) {
        int exponent = std::atoi(e + 1);
        int extra = 0;
        char *dot = std::strchr(buffer, '.');
        if (dot) extra = static_cast<int>(e - dot - 2);
        if (std::abs(exponent) + extra < digits) {
            std::snprintf(buffer, sizeof buffer, "%.*f", digits, d);
            out = buffer;
            size_t dot_pos = out.find('.');
            if (dot_pos != std::string::npos) {
                while (!out.empty() && out.back() == '0') out.pop_back();
                if (!out.empty() && out.back() == '.') out.pop_back();
            }
        }
    }
    if (!out.empty() && out[0] == '-') {
        bool only_zero = true;
        for (size_t i = 1; i < out.size(); ++i) if (out[i] != '0' && out[i] != '.') { only_zero = false; break; }
        if (only_zero) out = "0";
    }
    return out;
}
static std::string format_currency(int64_t cy)
{
    uint64_t magnitude = cy < 0 ? static_cast<uint64_t>(-(cy + 1)) + 1 : static_cast<uint64_t>(cy);
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%s%llu.%04llu", cy < 0 ? "-" : "", static_cast<unsigned long long>(magnitude / 10000),
                  static_cast<unsigned long long>(magnitude % 10000));
    return buffer;
}
static std::string ascii_to_lower(const std::u16string &text)
{
    std::string out;
    for (char16_t ch : text) {
        if (ch < 0x80) out += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        else out += '?';
    }
    return out;
}

static HRESULT convert_integer(const VValue &v, unsigned bits, bool is_signed, uint8_t *out)
{
    switch (v.kind) {
    case VValue::Empty: put_int(out, (bits + 7) / 8, 0); return S_OK;
    case VValue::Signed: {
        if (is_signed) {
            if (!fits_signed(v.sx, bits)) return DISP_E_OVERFLOW;
            put_int(out, (bits + 7) / 8, static_cast<uint64_t>(v.sx));
        } else {
            if (v.sx < 0 || !fits_unsigned(static_cast<uint64_t>(v.sx), bits)) return DISP_E_OVERFLOW;
            put_int(out, (bits + 7) / 8, static_cast<uint64_t>(v.sx));
        }
        return S_OK;
    }
    case VValue::Unsigned: {
        if (is_signed) {
            if (v.ux > static_cast<uint64_t>(INT64_MAX) || !fits_signed(static_cast<int64_t>(v.ux), bits)) return DISP_E_OVERFLOW;
            put_int(out, (bits + 7) / 8, v.ux);
        } else {
            if (!fits_unsigned(v.ux, bits)) return DISP_E_OVERFLOW;
            put_int(out, (bits + 7) / 8, v.ux);
        }
        return S_OK;
    }
    case VValue::Real: return real_to_int(v.real, is_signed, bits, out);
    case VValue::Decimal:
        return ole_decimal_to_integer(v.dec_lo, v.dec_hi, v.dec_scale, v.dec_negative, bits, is_signed, out);
    case VValue::Bool: {
        if (is_signed) {
            put_int(out, (bits + 7) / 8, static_cast<uint64_t>(v.sx));
        } else {
            uint64_t value = v.sx ? (bits >= 64 ? UINT64_MAX : (uint64_t{1} << bits) - 1) : 0;
            put_int(out, (bits + 7) / 8, value);
        }
        return S_OK;
    }
    case VValue::Currency: return real_to_int(static_cast<double>(v.sx) / 10000.0, is_signed, bits, out);
    case VValue::String: {
        ParsedNumber number = parse_number(v.text);
        if (!number.ok) return DISP_E_TYPEMISMATCH;
        if (number.exact_integer && !number.big) {
            if (number.negative) {
                if (!is_signed || number.magnitude > (uint64_t{1} << 63)) return DISP_E_OVERFLOW;
                int64_t value = number.magnitude == (uint64_t{1} << 63) ? INT64_MIN : -static_cast<int64_t>(number.magnitude);
                if (!fits_signed(value, bits)) return DISP_E_OVERFLOW;
                put_int(out, (bits + 7) / 8, static_cast<uint64_t>(value));
            } else {
                if (is_signed) {
                    if (number.magnitude > static_cast<uint64_t>(INT64_MAX) || !fits_signed(static_cast<int64_t>(number.magnitude), bits))
                        return DISP_E_OVERFLOW;
                    put_int(out, (bits + 7) / 8, number.magnitude);
                } else {
                    if (!fits_unsigned(number.magnitude, bits)) return DISP_E_OVERFLOW;
                    put_int(out, (bits + 7) / 8, number.magnitude);
                }
            }
            return S_OK;
        }
        if (number.big) return DISP_E_OVERFLOW;
        return real_to_int(number.approx, is_signed, bits, out);
    }
    default: return DISP_E_TYPEMISMATCH;
    }
}

static HRESULT convert_real(const VValue &v, unsigned digits, bool single, uint8_t *out)
{
    double d = 0;
    switch (v.kind) {
    case VValue::Empty: d = 0; break;
    case VValue::Signed: d = static_cast<double>(v.sx); break;
    case VValue::Unsigned: d = static_cast<double>(v.ux); break;
    case VValue::Real: d = v.real; break;
    case VValue::Decimal: {
        HRESULT hr = ole_decimal_to_double(v.dec_lo, v.dec_hi, v.dec_scale, v.dec_negative, &d);
        if (FAILED(hr)) return hr;
        break;
    }
    case VValue::Bool: d = static_cast<double>(v.sx); break;
    case VValue::Currency: d = static_cast<double>(v.sx) / 10000.0; break;
    case VValue::String: {
        ParsedNumber number = parse_number(v.text);
        if (!number.ok) return DISP_E_TYPEMISMATCH;
        if (!std::isfinite(number.approx)) return DISP_E_OVERFLOW;
        d = number.approx;
        break;
    }
    default: return DISP_E_TYPEMISMATCH;
    }
    if (!std::isfinite(d)) return DISP_E_OVERFLOW;
    if (single) {
        if (std::fabs(d) > FLT_MAX) return DISP_E_OVERFLOW;
        put_f32(out, static_cast<float>(d));
    } else {
        put_f64(out, d);
    }
    (void)digits;
    return S_OK;
}

static HRESULT convert_bool(const VValue &v, uint16_t wflags, uint8_t *out)
{
    (void)wflags;
    int16_t result = 0;
    switch (v.kind) {
    case VValue::Empty: result = 0; break;
    case VValue::Signed: result = v.sx ? -1 : 0; break;
    case VValue::Unsigned: result = v.ux ? -1 : 0; break;
    case VValue::Real: result = v.real != 0 ? -1 : 0; break;
    case VValue::Decimal: result = (v.dec_lo || v.dec_hi) ? -1 : 0; break;
    case VValue::Bool: result = v.sx ? -1 : 0; break;
    case VValue::Currency: result = v.sx ? -1 : 0; break;
    case VValue::String: {
        std::string lower = ascii_to_lower(v.text);
        size_t begin = lower.find_first_not_of(" \t\r\n"), end = lower.find_last_not_of(" \t\r\n");
        lower = begin == std::string::npos ? std::string() : lower.substr(begin, end - begin + 1);
        if (lower == "true" || lower == "#true#") { result = -1; break; }
        if (lower == "false" || lower == "#false#") { result = 0; break; }
        ParsedNumber number = parse_number(v.text);
        if (!number.ok) return DISP_E_TYPEMISMATCH;
        result = number.approx != 0 ? -1 : 0;
        break;
    }
    default: return DISP_E_TYPEMISMATCH;
    }
    put_int(out, 2, static_cast<uint64_t>(static_cast<uint16_t>(result)));
    return S_OK;
}

static HRESULT convert_bstr(const VValue &v, uint16_t wflags, uint32_t lcid, uint32_t *out_bstr, bool *allocated)
{
    std::u16string text;
    switch (v.kind) {
    case VValue::Empty: break;
    case VValue::String: text = v.text; break;
    case VValue::Signed: {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, "%lld", static_cast<long long>(v.sx));
        for (char *p = buffer; *p; ++p) text += static_cast<char16_t>(*p);
        break;
    }
    case VValue::Unsigned: {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, "%llu", static_cast<unsigned long long>(v.ux));
        for (char *p = buffer; *p; ++p) text += static_cast<char16_t>(*p);
        break;
    }
    case VValue::Bool: {
        std::string s = (wflags & (VARIANT_ALPHABOOL | VARIANT_LOCALBOOL)) ? (v.sx ? "True" : "False") : (v.sx ? "-1" : "0");
        for (char ch : s) text += static_cast<char16_t>(static_cast<unsigned char>(ch));
        break;
    }
    case VValue::Real: {
        if ((v.source_vt & VT_TYPEMASK) == VT_DATE) {
            std::string s;
            HRESULT hr = ole_date_to_string(v.real, lcid, &s);
            if (FAILED(hr)) return hr;
            append_ascii(text, s);
            break;
        }
        bool single = (v.source_vt & VT_TYPEMASK) == VT_R4;
        append_ascii(text, format_real(v.real, single ? 7 : 15));
        break;
    }
    case VValue::Decimal:
        append_ascii(text, ole_decimal_to_string(v.dec_lo, v.dec_hi, v.dec_scale, v.dec_negative, lcid));
        break;
    case VValue::Currency: {
        std::string s = format_currency(v.sx);
        for (char ch : s) text += static_cast<char16_t>(static_cast<unsigned char>(ch));
        break;
    }
    default: return DISP_E_TYPEMISMATCH;
    }
    uint32_t bstr = allocate_bstr_wide(text);
    if (!bstr) return E_OUTOFMEMORY;
    *out_bstr = bstr;
    *allocated = true;
    return S_OK;
}

static HRESULT convert_currency(const VValue &v, uint8_t *out)
{
    int64_t cy = 0;
    switch (v.kind) {
    case VValue::Empty: cy = 0; break;
    case VValue::Currency: cy = v.sx; break;
    case VValue::Decimal:
        return ole_decimal_to_currency(v.dec_lo, v.dec_hi, v.dec_scale, v.dec_negative, out);
    case VValue::Signed:
        if (__builtin_mul_overflow(v.sx, int64_t{10000}, &cy)) return DISP_E_OVERFLOW;
        break;
    case VValue::Unsigned:
        if (v.ux > static_cast<uint64_t>(INT64_MAX) / 10000) return DISP_E_OVERFLOW;
        cy = static_cast<int64_t>(v.ux) * 10000;
        break;
    case VValue::Bool: cy = v.sx * 10000; break;
    case VValue::Real: {
        double scaled = v.real * 10000.0;
        if (!std::isfinite(scaled) || scaled < -9223372036854775808.0 || scaled >= 9223372036854775808.0) return DISP_E_OVERFLOW;
        cy = static_cast<int64_t>(round_half_even(scaled));
        break;
    }
    case VValue::String: {
        ParsedNumber number = parse_number(v.text);
        if (!number.ok) return DISP_E_TYPEMISMATCH;
        if (!std::isfinite(number.approx)) return DISP_E_OVERFLOW;
        double scaled = number.approx * 10000.0;
        if (!std::isfinite(scaled) || scaled < -9223372036854775808.0 || scaled >= 9223372036854775808.0) return DISP_E_OVERFLOW;
        cy = static_cast<int64_t>(round_half_even(scaled));
        break;
    }
    default: return DISP_E_TYPEMISMATCH;
    }
    put_int(out, 8, static_cast<uint64_t>(cy));
    return S_OK;
}

static HRESULT convert_decimal(const VValue &v, uint32_t lcid, uint8_t out[16])
{
    switch (v.kind) {
    case VValue::Empty: return ole_decimal_from_i64(0, out);
    case VValue::Signed: return ole_decimal_from_i64(v.sx, out);
    case VValue::Unsigned: return ole_decimal_from_u64(v.ux, out);
    case VValue::Real: return ole_decimal_from_real(v.real, out);
    case VValue::Bool: return ole_decimal_from_i64(v.sx, out);
    case VValue::Currency: return ole_decimal_from_currency(v.sx, out);
    case VValue::String: return ole_decimal_from_string(v.text, lcid, out);
    case VValue::Decimal: return ole_decimal_copy(v.dec_lo, v.dec_hi, v.dec_scale, v.dec_negative, out);
    default: return DISP_E_TYPEMISMATCH;
    }
}

static HRESULT write_converted(uint32_t dest, const VValue &v, uint16_t vt, uint16_t wflags, uint32_t lcid)
{
    uint16_t tflags = vt & 0xf000, base = vt & VT_TYPEMASK;
    if (tflags & (VT_BYREF | VT_VECTOR | VT_RESERVED | VT_ARRAY)) return DISP_E_TYPEMISMATCH;
    if (base == VT_EMPTY) {
        if (v.kind == VValue::Null || v.kind == VValue::Array || v.source_error) return DISP_E_TYPEMISMATCH;
        HRESULT hr = variant_clear(dest);
        if (FAILED(hr)) return hr;
        zero_guest(dest, 16);
        return S_OK;
    }
    if (base == VT_NULL) {
        if (v.kind == VValue::Array || v.source_error) return DISP_E_TYPEMISMATCH;
        HRESULT hr = variant_clear(dest);
        if (FAILED(hr)) return hr;
        zero_guest(dest, 16);
        M16(dest) = VT_NULL;
        return S_OK;
    }
    if (v.kind == VValue::Array || v.kind == VValue::Unsupported) return DISP_E_TYPEMISMATCH;
    if (v.kind == VValue::Null) return DISP_E_TYPEMISMATCH;
    if (v.kind == VValue::Object && base != VT_EMPTY && base != VT_NULL) return DISP_E_TYPEMISMATCH;
    if (base == VT_DECIMAL) {
        uint8_t dec[16] = {};
        HRESULT hr = convert_decimal(v, lcid, dec);
        if (FAILED(hr)) return hr;
        hr = variant_clear(dest);
        if (FAILED(hr)) return hr;
        zero_guest(dest, 16);
        std::memcpy(&M8(dest), dec, 16);
        M16(dest) = vt;
        return S_OK;
    }
    if (base == VT_DATE && v.kind == VValue::String) {
        double date = 0;
        HRESULT hr = ole_date_from_string(v.text, lcid, &date);
        if (FAILED(hr)) return hr;
        hr = variant_clear(dest);
        if (FAILED(hr)) return hr;
        zero_guest(dest, 16);
        M16(dest) = vt;
        put_f64(&M8(dest + 8), date);
        return S_OK;
    }
    uint8_t out[8] = {};
    uint32_t new_bstr = 0, new_array = 0;
    bool have_bstr = false, have_array = false;
    HRESULT hr = S_OK;
    switch (base) {
    case VT_I1: hr = convert_integer(v, 8, true, out); break;
    case VT_UI1: hr = convert_integer(v, 8, false, out); break;
    case VT_I2: hr = convert_integer(v, 16, true, out); break;
    case VT_UI2: hr = convert_integer(v, 16, false, out); break;
    case VT_I4: case VT_INT: case VT_ERROR: hr = convert_integer(v, 32, true, out); break;
    case VT_UI4: case VT_UINT: hr = convert_integer(v, 32, false, out); break;
    case VT_I8: hr = convert_integer(v, 64, true, out); break;
    case VT_UI8: hr = convert_integer(v, 64, false, out); break;
    case VT_R4: hr = convert_real(v, 7, true, out); break;
    case VT_R8: case VT_DATE: hr = convert_real(v, 15, false, out); break;
    case VT_CY: hr = convert_currency(v, out); break;
    case VT_BOOL: hr = convert_bool(v, wflags, out); break;
    case VT_BSTR:
        hr = convert_bstr(v, wflags, lcid, &new_bstr, &have_bstr);
        if (SUCCEEDED(hr)) put_int(out, 4, new_bstr);
        break;
    default: hr = DISP_E_TYPEMISMATCH; break;
    }
    if (FAILED(hr)) return hr;
    hr = variant_clear(dest);
    if (FAILED(hr)) {
        if (have_bstr) bstr_free(new_bstr);
        if (have_array) ole_safe_array_destroy(new_array);
        return hr;
    }
    zero_guest(dest, 16);
    M16(dest) = vt;
    std::memcpy(&M8(dest + 8), out, 8);
    return S_OK;
}

static HRESULT variant_clear(uint32_t v)
{
    if (!v) return E_INVALIDARG;
    uint16_t vt = M16(v);
    if (!valid_variant_type(vt)) return DISP_E_BADVARTYPE;
    uint16_t flags = vt & 0xf000, base = vt & VT_TYPEMASK;
    if (!(flags & VT_BYREF)) {
        if ((flags & VT_ARRAY) || base == 27 /* VT_SAFEARRAY */) {
            uint32_t array = M32(v + 8);
            if (array) {
                HRESULT hr = ole_safe_array_destroy(array);
                if (FAILED(hr)) return hr;
            }
        } else if (base == VT_BSTR) {
            bstr_free(M32(v + 8));
        } else if (base == VT_UNKNOWN || base == VT_DISPATCH) {
            if (!guest_release(M32(v + 8))) return E_INVALIDARG;
        }
    }
    zero_guest(v, 16);
    return S_OK;
}

static HRESULT variant_copy(uint32_t dest, uint32_t src)
{
    if (!dest || !src) return E_INVALIDARG;
    uint16_t vt = M16(src);
    if (!valid_variant_type(vt)) return DISP_E_BADVARTYPE;
    if (dest == src) return S_OK;
    uint16_t flags = vt & 0xf000, base = vt & VT_TYPEMASK;
    uint32_t copy_bstr = 0, copy_array = 0;
    uint32_t object = 0;
    bool added_object = false;
    if (!(flags & VT_BYREF)) {
        if ((flags & VT_ARRAY) || base == 27) {
            HRESULT hr = ole_safe_array_copy(M32(src + 8), &copy_array);
            if (FAILED(hr)) return hr;
        } else if (base == VT_BSTR) {
            uint32_t source = M32(src + 8);
            copy_bstr = source ? bstr_clone(source) : allocate_bstr(0, 0);
            if (!copy_bstr) return E_OUTOFMEMORY;
        } else if (base == VT_UNKNOWN || base == VT_DISPATCH) {
            object = M32(src + 8);
            if (object && !guest_addref(object)) return E_INVALIDARG;
            added_object = object != 0;
        }
    }
    HRESULT hr = variant_clear(dest);
    if (FAILED(hr)) {
        if (copy_bstr) bstr_free(copy_bstr);
        if (copy_array) ole_safe_array_destroy(copy_array);
        if (added_object) guest_release(object);
        return hr;
    }
    zero_guest(dest, 16);
    M16(dest) = vt;
    M16(dest + 2) = M16(src + 2);
    M16(dest + 4) = M16(src + 4);
    M16(dest + 6) = M16(src + 6);
    if (!(flags & VT_BYREF) && ((flags & VT_ARRAY) || base == 27)) {
        M32(dest + 8) = copy_array;
    } else if (!(flags & VT_BYREF) && base == VT_BSTR) {
        M32(dest + 8) = copy_bstr;
    } else if (!(flags & VT_BYREF) && (base == VT_UNKNOWN || base == VT_DISPATCH)) {
        M32(dest + 8) = object;
    } else {
        M64(dest + 8) = M64(src + 8);
    }
    return S_OK;
}

static HRESULT variant_copy_ind(uint32_t dest, uint32_t src)
{
    if (!dest || !src) return E_INVALIDARG;
    uint16_t vt = M16(src);
    if (!valid_variant_type(vt)) return DISP_E_BADVARTYPE;
    if (!(vt & VT_BYREF)) return variant_copy(dest, src);
    uint16_t flags = vt & 0xf000, base = vt & VT_TYPEMASK;
    if (base == VT_VARIANT) {
        uint32_t ptr = M32(src + 8);
        if (!ptr || ptr == src) return E_INVALIDARG;
        if (M16(ptr) == (VT_VARIANT | VT_BYREF)) return E_INVALIDARG;
        return variant_copy_ind(dest, ptr);
    }
    VValue value;
    HRESULT hr = read_value(src, value);
    if (FAILED(hr)) return hr;
    if (flags & VT_ARRAY) {
        uint32_t copy = 0;
        hr = ole_safe_array_copy(value.ptr, &copy);
        if (FAILED(hr)) return hr;
        hr = variant_clear(dest);
        if (FAILED(hr)) { if (copy) ole_safe_array_destroy(copy); return hr; }
        zero_guest(dest, 16);
        M16(dest) = vt & ~VT_BYREF;
        M32(dest + 8) = copy;
        return S_OK;
    }
    if (base == VT_UNKNOWN || base == VT_DISPATCH) {
        if (value.ptr && !guest_addref(value.ptr)) return E_INVALIDARG;
        hr = variant_clear(dest);
        if (FAILED(hr)) {
            if (value.ptr) guest_release(value.ptr);
            return hr;
        }
        zero_guest(dest, 16);
        M16(dest) = vt & ~VT_BYREF;
        M32(dest + 8) = value.ptr;
        return S_OK;
    }
    return write_converted(dest, value, static_cast<uint16_t>(vt & ~VT_BYREF), 0, 0);
}

static HRESULT array_pointer_from(uint32_t src, uint16_t svt, uint32_t *out)
{
    if (svt & VT_BYREF) {
        uint32_t at = M32(src + 8);
        if (!at) return DISP_E_TYPEMISMATCH;
        *out = M32(at);
    } else {
        *out = M32(src + 8);
    }
    return S_OK;
}
static HRESULT variant_change_impl(uint32_t dest, uint32_t src, uint32_t lcid, uint16_t wflags, uint16_t vt, int depth)
{
    if (!dest || !src) return E_INVALIDARG;
    if (vt == VT_CLSID) return DISP_E_BADVARTYPE;
    uint16_t svt = M16(src);
    if (!valid_variant_type(svt)) return DISP_E_BADVARTYPE;
    if (!valid_variant_type(vt)) return DISP_E_BADVARTYPE;
    uint16_t sflags = svt & 0xf000, sbase = svt & VT_TYPEMASK;
    uint16_t tflags = vt & 0xf000, tbase = vt & VT_TYPEMASK;
    if (svt == vt && !(svt & VT_BYREF)) return variant_copy(dest, src);
    if ((sflags & VT_ARRAY) || (tflags & VT_ARRAY)) {
        // Microsoft's documentation: arrays of one type are not converted to arrays of another; only
        // a UI1 vector and a BSTR convert through each other (BstrFromVector/VectorFromBstr).
        if (tflags == 0 && tbase == VT_BSTR && (sflags & VT_ARRAY) && sbase == VT_UI1) {
            uint32_t psa = 0;
            HRESULT hr = array_pointer_from(src, svt, &psa);
            if (FAILED(hr)) return hr;
            const uint8_t *bytes = nullptr;
            uint32_t count = 0;
            hr = ole_safe_array_vector_ui1(psa, &bytes, &count);
            if (FAILED(hr)) return hr;
            uint32_t bstr = allocate_bstr_bytes(bytes, count);
            if (!bstr) return E_OUTOFMEMORY;
            hr = variant_clear(dest);
            if (FAILED(hr)) { bstr_free(bstr); return hr; }
            zero_guest(dest, 16);
            M16(dest) = vt;
            M32(dest + 8) = bstr;
            return S_OK;
        }
        if (tflags == VT_ARRAY && tbase == VT_UI1 && !(sflags & VT_ARRAY) && (sflags & ~VT_BYREF) == 0 &&
            sbase == VT_BSTR) {
            uint32_t bstr = 0;
            if (sflags & VT_BYREF) {
                uint32_t at = M32(src + 8);
                if (!at) return DISP_E_TYPEMISMATCH;
                bstr = M32(at);
            } else {
                bstr = M32(src + 8);
            }
            if (!bstr || !ole_guest_readable(bstr - 4, 4)) return E_INVALIDARG;
            uint32_t bytes = M32(bstr - 4);
            if (!ole_guest_readable(bstr, bytes ? bytes : 1)) return E_INVALIDARG;
            uint32_t array = ole_safe_array_from_guest_bytes_ui1(bstr, bytes);
            if (!array) return E_OUTOFMEMORY;
            HRESULT hr = variant_clear(dest);
            if (FAILED(hr)) { ole_safe_array_destroy(array); return hr; }
            zero_guest(dest, 16);
            M16(dest) = vt;
            M32(dest + 8) = array;
            return S_OK;
        }
        if (tflags == VT_ARRAY && (sflags & VT_ARRAY) && (sflags & VT_BYREF) && sbase == tbase) {
            uint32_t psa = 0;
            HRESULT hr = array_pointer_from(src, svt, &psa);
            if (FAILED(hr)) return hr;
            uint32_t copy = 0;
            hr = ole_safe_array_copy(psa, &copy);
            if (FAILED(hr)) return hr;
            hr = variant_clear(dest);
            if (FAILED(hr)) { if (copy) ole_safe_array_destroy(copy); return hr; }
            zero_guest(dest, 16);
            M16(dest) = vt;
            M32(dest + 8) = copy;
            return S_OK;
        }
        return DISP_E_TYPEMISMATCH;
    }
    VValue value;
    HRESULT hr = read_value(src, value);
    if (FAILED(hr)) return hr;
    if (value.kind == VValue::Object && (svt & VT_TYPEMASK) == VT_DISPATCH && tflags == 0 && tbase != VT_EMPTY &&
        tbase != VT_NULL && tbase != VT_DISPATCH && tbase != VT_UNKNOWN && tbase != VT_VARIANT && tbase != VT_RECORD) {
        if (wflags & 0x01) return DISP_E_TYPEMISMATCH; // VARIANT_NOVALUEPROP
        if (depth >= 8) return DISP_E_TYPEMISMATCH;
        uint32_t temp = guest_alloc(16);
        if (!temp) return E_OUTOFMEMORY;
        zero_guest(temp, 16);
        hr = ole_dispatch_default_value(value.ptr, lcid, temp);
        if (SUCCEEDED(hr)) hr = variant_change_impl(dest, temp, lcid, wflags, vt, depth + 1);
        variant_clear(temp);
        guest_free(temp);
        return hr;
    }
    return write_converted(dest, value, vt, wflags, lcid);
}
static HRESULT variant_change_type(uint32_t dest, uint32_t src, uint32_t lcid, uint16_t wflags, uint16_t vt)
{
    return variant_change_impl(dest, src, lcid, wflags, vt, 0);
}

} // namespace

uint32_t ole_bstr_alloc(uint32_t text, uint32_t length) { return allocate_bstr(text, length); }
uint32_t ole_bstr_clone(uint32_t bstr) { return bstr_clone(bstr); }
void ole_bstr_free(uint32_t bstr) { bstr_free(bstr); }
uint32_t ole_bstr_len(uint32_t bstr) { return bstr ? M32(bstr - 4) / 2 : 0; }
bool ole_guest_addref(uint32_t object) { return guest_addref(object); }
bool ole_guest_release(uint32_t object) { return guest_release(object); }
HRESULT ole_variant_clear(uint32_t v) { return variant_clear(v); }
HRESULT ole_variant_copy(uint32_t dest, uint32_t src) { return variant_copy(dest, src); }
HRESULT ole_variant_copy_ind(uint32_t dest, uint32_t src) { return variant_copy_ind(dest, src); }
uint32_t ole_bstr_alloc_bytes(const uint8_t *bytes, uint32_t count) { return allocate_bstr_bytes(bytes, count); }
HRESULT ole_variant_change_type(uint32_t dest, uint32_t src, uint32_t lcid, uint16_t wflags, uint16_t vt)
{
    return variant_change_type(dest, src, lcid, wflags, vt);
}
HRESULT ole_vari8_from_str(uint32_t bstr, uint32_t out)
{
    if (!out) return E_INVALIDARG;
    VValue value;
    value.kind = VValue::String;
    value.text = bstr_text(bstr);
    uint8_t bytes[8] = {};
    HRESULT hr = convert_integer(value, 64, true, bytes);
    if (SUCCEEDED(hr)) std::memcpy(&M8(out), bytes, 8);
    return hr;
}
