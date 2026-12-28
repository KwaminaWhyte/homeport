// COM automation tests beyond the basics: DECIMAL, DATE, arrays, records and dispatch.
#pragma once

static BSTR alloc_ascii(const char *ascii)
{
    u16 text[64];
    u32 n = strlen_ascii(ascii);
    for (u32 i = 0; i < n; ++i) text[i] = (u16)(unsigned char)ascii[i];
    text[n] = 0;
    return SysAllocString(text);
}
static Variant make_r8(double value)
{
    Variant v;
    VariantInit(&v);
    v.vt = VT_R8;
    v.dblVal = value;
    return v;
}
static Variant make_cy(long long value)
{
    Variant v;
    VariantInit(&v);
    v.vt = VT_CY;
    v.cyVal = value;
    return v;
}
static void set_decimal(Variant *v, u8 scale, u8 sign, u32 hi, u32 mid, u32 lo)
{
    u8 *p = (u8 *)v;
    for (int i = 0; i < 16; ++i) p[i] = 0;
    p[0] = VT_DECIMAL;
    p[2] = scale;
    p[3] = sign;
    *(u32 *)(void *)(p + 4) = hi;
    *(u32 *)(void *)(p + 8) = lo;
    *(u32 *)(void *)(p + 12) = mid;
}
static bool decimal_is(const Variant *v, u8 scale, u8 sign, u32 hi, u32 mid, u32 lo)
{
    const u8 *p = (const u8 *)v;
    return v->vt == VT_DECIMAL && p[2] == scale && p[3] == sign && *(const u32 *)(const void *)(p + 4) == hi &&
           *(const u32 *)(const void *)(p + 8) == lo && *(const u32 *)(const void *)(p + 12) == mid;
}
static bool bstr_bytes_are(BSTR text, const u8 *bytes, u32 count)
{
    if (!text) return false;
    if (((u32 *)(void *)text)[-1] != count) return false;
    const u8 *raw = (const u8 *)text;
    for (u32 i = 0; i < count; ++i) if (raw[i] != bytes[i]) return false;
    return raw[count] == 0 && raw[count + 1] == 0;
}

static void variant_decimal()
{
    Variant out = make_int(9);
    Variant src = make_int(12345);
    say("I4 to DECIMAL", VariantChangeType(&out, &src, 0, VT_DECIMAL) == S_OK_ && decimal_is(&out, 0, 0, 0, 0, 12345));
    out = make_int(9);
    src = make_int(-42);
    say("negative I4 to DECIMAL", VariantChangeType(&out, &src, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 0, 0x80, 0, 0, 42));
    Variant text = make_bstr("12.34");
    out = make_int(9);
    say("BSTR to DECIMAL", VariantChangeType(&out, &text, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 2, 0, 0, 0, 1234));
    VariantClear(&text);

    Variant dec;
    set_decimal(&dec, 2, 0, 0, 0, 12345);
    out = make_int(9);
    say("DECIMAL to BSTR", VariantChangeTypeEx(&out, &dec, 0x0409, 0, VT_BSTR) == S_OK_ && out.vt == VT_BSTR &&
        bstr_is(out.bstrVal, "123.45"));
    VariantClear(&out);
    set_decimal(&dec, 2, 0, 0, 0, 150);
    say("DECIMAL to BSTR drops trailing zeros", VariantChangeTypeEx(&out, &dec, 0x0409, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "1.5"));
    VariantClear(&out);
    set_decimal(&dec, 10, 0, 0, 0, 1);
    say("DECIMAL small scale to BSTR", VariantChangeTypeEx(&out, &dec, 0x0409, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "0.0000000001"));
    VariantClear(&out);
    set_decimal(&dec, 0, 0, 0, 0, 0xffffffffu);
    say("DECIMAL 32-bit value to BSTR", VariantChangeType(&out, &dec, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "4294967295"));
    VariantClear(&out);
    set_decimal(&dec, 0, 0, 0, 1, 0);
    say("DECIMAL 64-bit value to BSTR", VariantChangeType(&out, &dec, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "4294967296"));
    VariantClear(&out);
    set_decimal(&dec, 2, 0, 0, 0, 12345);
    say("DECIMAL to BSTR German locale", VariantChangeTypeEx(&out, &dec, 0x0407, 0, VT_BSTR) == S_OK_ &&
        out.vt == VT_BSTR && bstr_is(out.bstrVal, "123,45"));
    VariantClear(&out);

    say("DECIMAL to R8", VariantChangeType(&out, &dec, 0, VT_R8) == S_OK_ && out.vt == VT_R8 &&
        out.dblVal > 123.449 && out.dblVal < 123.451);
    set_decimal(&dec, 1, 0x80, 0, 0, 15);
    say("DECIMAL -1.5 to R8", VariantChangeType(&out, &dec, 0, VT_R8) == S_OK_ && out.vt == VT_R8 &&
        out.dblVal == -1.5);
    set_decimal(&dec, 1, 0, 0, 0, 25);
    say("DECIMAL 2.5 to I4 rounds even", VariantChangeType(&out, &dec, 0, VT_I4) == S_OK_ && out.vt == VT_I4 &&
        out.lVal == 2);
    set_decimal(&dec, 1, 0, 0, 0, 35);
    say("DECIMAL 3.5 to I4 rounds even", VariantChangeType(&out, &dec, 0, VT_I4) == S_OK_ && out.lVal == 4);
    set_decimal(&dec, 1, 0x80, 0, 0, 15);
    say("DECIMAL -1.5 to I4", VariantChangeType(&out, &dec, 0, VT_I4) == S_OK_ && out.lVal == -2);
    set_decimal(&dec, 0, 0, 0, 0, 0x80000000u);
    say("DECIMAL 2147483648 overflows I4", VariantChangeType(&out, &dec, 0, VT_I4) == DISP_E_OVERFLOW_);
    say("DECIMAL overflow keeps destination", out.vt == VT_I4 && out.lVal == -2);
    set_decimal(&dec, 0, 0x80, 0, 0, 0x80000000u);
    say("DECIMAL -2147483648 to I4", VariantChangeType(&out, &dec, 0, VT_I4) == S_OK_ && out.lVal == (long)0x80000000u);
    set_decimal(&dec, 0, 0x80, 0, 0, 1);
    say("negative DECIMAL to UI4 overflows", VariantChangeType(&out, &dec, 0, VT_UI4) == DISP_E_OVERFLOW_);
    set_decimal(&dec, 1, 0x80, 0, 0, 4);
    out = make_int(9);
    say("DECIMAL -0.4 to UI4 rounds to 0", VariantChangeType(&out, &dec, 0, VT_UI4) == S_OK_ && out.vt == VT_UI4 &&
        out.ulVal == 0);
    set_decimal(&dec, 2, 0, 0, 0, 12345);
    say("DECIMAL to CY", VariantChangeType(&out, &dec, 0, VT_CY) == S_OK_ && out.vt == VT_CY &&
        out.cyVal == 1234500);
    set_decimal(&dec, 1, 0, 0, 0, 125);
    say("DECIMAL to DATE", VariantChangeType(&out, &dec, 0, VT_DATE) == S_OK_ && out.vt == VT_DATE &&
        out.date == 12.5);

    Variant real = make_r8(12.34);
    out = make_int(9);
    say("R8 12.34 to DECIMAL", VariantChangeType(&out, &real, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 2, 0, 0, 0, 1234));
    real.dblVal = 0.1;
    out = make_int(9);
    say("R8 0.1 to DECIMAL", VariantChangeType(&out, &real, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 1, 0, 0, 0, 1));
    real.dblVal = 1e30;
    out = make_int(9);
    say("R8 1e30 to DECIMAL overflows", VariantChangeType(&out, &real, 0, VT_DECIMAL) == DISP_E_OVERFLOW_ &&
        out.vt == VT_I4 && out.lVal == 9);
    Variant cy = make_cy(50000);
    out = make_int(9);
    say("CY 5 to DECIMAL", VariantChangeType(&out, &cy, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 4, 0, 0, 0, 50000));
    VariantClear(&out);
    out = make_int(9);
    Variant cy_dec = make_cy(50000);
    Variant cy_out = {};
    say("CY to DECIMAL to BSTR", VariantChangeType(&cy_out, &cy_dec, 0, VT_DECIMAL) == S_OK_ &&
        VariantChangeType(&cy_out, &cy_out, 0, VT_BSTR) == S_OK_ && bstr_is(cy_out.bstrVal, "5"));
    VariantClear(&cy_out);
    Variant empty = {};
    say("EMPTY to DECIMAL", VariantChangeType(&out, &empty, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 0, 0, 0, 0, 0));
    Variant nothing = {};
    nothing.vt = VT_NULL;
    out = make_int(9);
    say("NULL to DECIMAL fails", VariantChangeType(&out, &nothing, 0, VT_DECIMAL) == DISP_E_TYPEMISMATCH_ &&
        out.vt == VT_I4 && out.lVal == 9);
    Variant max_text = make_bstr("79228162514264337593543950335");
    say("max DECIMAL from BSTR", VariantChangeType(&out, &max_text, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 0, 0, 0xffffffffu, 0xffffffffu, 0xffffffffu));
    Variant max_bstr = {};
    say("max DECIMAL to BSTR", VariantChangeType(&max_bstr, &out, 0, VT_BSTR) == S_OK_ &&
        bstr_is(max_bstr.bstrVal, "79228162514264337593543950335"));
    VariantClear(&max_bstr);
    VariantClear(&max_text);
    Variant over_text = make_bstr("79228162514264337593543950336");
    say("too large DECIMAL from BSTR overflows", VariantChangeType(&out, &over_text, 0, VT_DECIMAL) == DISP_E_OVERFLOW_);
    VariantClear(&over_text);
    Variant bad = make_bstr("abc");
    say("bad BSTR to DECIMAL mismatch", VariantChangeType(&out, &bad, 0, VT_DECIMAL) == DISP_E_TYPEMISMATCH_);
    VariantClear(&bad);

    set_decimal(&dec, 2, 0x80, 0, 0, 12345);
    Variant copy = make_int(9);
    say("VariantCopy DECIMAL", VariantCopy(&copy, &dec) == S_OK_ && decimal_is(&copy, 2, 0x80, 0, 0, 12345));
    say("VariantClear DECIMAL", VariantClear(&copy) == S_OK_ && copy.vt == VT_EMPTY && copy.llVal == 0);
    u8 raw[16];
    for (int i = 0; i < 16; ++i) raw[i] = 0;
    raw[2] = 1;
    raw[3] = 0x80;
    *(u32 *)(void *)(raw + 8) = 15;
    Variant ref = {};
    ref.vt = VT_DECIMAL | VT_BYREF;
    ref.byref = raw;
    Variant ind = make_int(9);
    say("VariantCopyInd byref DECIMAL", VariantCopyInd(&ind, &ref) == S_OK_ && decimal_is(&ind, 1, 0x80, 0, 0, 15));
    say("byref DECIMAL to BSTR", VariantChangeTypeEx(&out, &ref, 0x0409, 0, VT_BSTR) == S_OK_ && bstr_is(out.bstrVal, "-1.5"));
    VariantClear(&out);
}

static void variant_date()
{
    Variant out = make_int(9);
    Variant d = {};
    d.vt = VT_DATE;
    d.date = 2.5;
    say("DATE 2.5 to BSTR en-US", VariantChangeTypeEx(&out, &d, 0x0409, 0, VT_BSTR) == S_OK_ && out.vt == VT_BSTR &&
        bstr_is(out.bstrVal, "1/1/1900 12:00:00 PM"));
    VariantClear(&out);
    d.date = 2.0;
    say("DATE 2 to BSTR", VariantChangeTypeEx(&out, &d, 0x0409, 0, VT_BSTR) == S_OK_ && bstr_is(out.bstrVal, "1/1/1900"));
    VariantClear(&out);
    d.date = 0.5;
    say("DATE 0.5 to BSTR time only", VariantChangeTypeEx(&out, &d, 0x0409, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "12:00:00 PM"));
    VariantClear(&out);
    d.date = 36526.0;
    say("DATE 2000-01-01 to BSTR", VariantChangeTypeEx(&out, &d, 0x0409, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "1/1/2000"));
    VariantClear(&out);
    d.date = 36526.75;
    say("DATE 2000-01-01 18:00 to BSTR", VariantChangeTypeEx(&out, &d, 0x0409, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "1/1/2000 6:00:00 PM"));
    VariantClear(&out);
    d.date = -1.25;
    say("negative DATE to BSTR", VariantChangeTypeEx(&out, &d, 0x0409, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "12/29/1899 6:00:00 AM"));
    VariantClear(&out);
    d.date = 2.5;
    say("DATE to BSTR German locale", VariantChangeTypeEx(&out, &d, 0x0407, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "01.01.1900 12:00:00"));
    VariantClear(&out);

    Variant text = make_bstr("1/1/1900 12:00:00 PM");
    Variant got = make_int(9);
    say("BSTR to DATE en-US", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ && got.vt == VT_DATE &&
        got.date == 2.5);
    VariantClear(&text);
    text = make_bstr("1/1/1900");
    say("date only BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ && got.date == 2.0);
    VariantClear(&text);
    text = make_bstr("12:00:00 PM");
    say("time only BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ && got.date == 0.5);
    VariantClear(&text);
    text = make_bstr("2000-01-01");
    say("ISO BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ && got.date == 36526.0);
    VariantClear(&text);
    text = make_bstr("January 1, 1900");
    say("month name BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ && got.date == 2.0);
    VariantClear(&text);
    text = make_bstr("1-Jan-1900");
    say("day-month BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ && got.date == 2.0);
    VariantClear(&text);
    text = make_bstr("1/2/00");
    say("two digit year BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ &&
        got.date == 36527.0);
    VariantClear(&text);
    text = make_bstr("01.01.1900");
    say("German BSTR to DATE", VariantChangeTypeEx(&got, &text, 0x0407, 0, VT_DATE) == S_OK_ && got.date == 2.0);
    BSTR byref_text = text.bstrVal;
    Variant ref_text = {};
    ref_text.vt = VT_BSTR | VT_BYREF;
    ref_text.byref = &byref_text;
    VariantClear(&got);
    say("byref BSTR to DATE", VariantChangeTypeEx(&got, &ref_text, 0x0407, 0, VT_DATE) == S_OK_ && got.date == 2.0);
    VariantClear(&got);
    VariantClear(&text);
    text = make_bstr("2/29/2001");
    say("invalid day BSTR to DATE promotes", VariantChangeTypeEx(&got, &text, 0x0409, 0, VT_DATE) == S_OK_ &&
        got.date == 36951.0);
    VariantClear(&text);
    Variant bad = make_bstr("not a date");
    got = make_int(9);
    say("bad BSTR to DATE mismatch", VariantChangeTypeEx(&got, &bad, 0x0409, 0, VT_DATE) == DISP_E_TYPEMISMATCH_ &&
        got.vt == VT_I4 && got.lVal == 9);
    VariantClear(&bad);
    bad = make_bstr("12345");
    say("numeric BSTR to DATE mismatch", VariantChangeTypeEx(&got, &bad, 0x0409, 0, VT_DATE) == DISP_E_TYPEMISMATCH_);
    VariantClear(&bad);
}

static void variant_arrays()
{
    Array *bytes = SafeArrayCreateVector(VT_UI1, 0, 12);
    if (!bytes) {
        say("create UI1 vector", false);
        return;
    }
    const u8 hello[12] = {'H', 'e', 'l', 'l', 'o', ' ', 'W', 'o', 'r', 'l', 'd', 0};
    void *data = nullptr;
    SafeArrayAccessData(bytes, &data);
    memcpy(data, hello, 12);
    SafeArrayUnaccessData(bytes);
    Variant array = {};
    array.vt = VT_ARRAY | VT_UI1;
    array.parray = bytes;
    Variant out = make_int(9);
    say("UI1 array to BSTR", VariantChangeType(&out, &array, 0, VT_BSTR) == S_OK_ && out.vt == VT_BSTR &&
        bstr_bytes_are(out.bstrVal, hello, 12));
    VariantClear(&out);
    BSTR direct = nullptr;
    say("BstrFromVector", BstrFromVector(bytes, &direct) == S_OK_ && bstr_bytes_are(direct, hello, 12));
    SysFreeString(direct);

    Variant inplace = {};
    inplace.vt = VT_ARRAY | VT_UI1;
    inplace.parray = SafeArrayCreateVector(VT_UI1, 0, 4);
    if (inplace.parray) {
        u8 tiny[4] = {'a', 'b', 'c', 0};
        SafeArrayAccessData((Array *)inplace.parray, &data);
        memcpy(data, tiny, 4);
        SafeArrayUnaccessData((Array *)inplace.parray);
        say("UI1 array to BSTR in place", VariantChangeType(&inplace, &inplace, 0, VT_BSTR) == S_OK_ &&
            inplace.vt == VT_BSTR && bstr_bytes_are(inplace.bstrVal, tiny, 4));
        VariantClear(&inplace);
    }

    u16 text[] = {'p', '=', '1', 0};
    BSTR source = SysAllocString(text);
    Variant str = {};
    str.vt = VT_BSTR;
    str.bstrVal = source;
    Variant arr_out = make_int(9);
    say("BSTR to UI1 array", VariantChangeType(&arr_out, &str, 0, VT_ARRAY | VT_UI1) == S_OK_ &&
        arr_out.vt == (VT_ARRAY | VT_UI1) && arr_out.parray);
    if (arr_out.parray) {
        Array *a = (Array *)arr_out.parray;
        const u8 expect[6] = {'p', 0, '=', 0, '1', 0};
        long lb = 0, ub = 0;
        u32 elems = a->rgsabound[0].cElements;
        SafeArrayAccessData(a, &data);
        bool bytes_same = true;
        const u8 *raw = (const u8 *)data;
        for (int k = 0; k < 6; ++k) if (raw[k] != expect[k]) bytes_same = false;
        bool same = elems == 6 && SafeArrayGetLBound(a, 1, &lb) == S_OK_ && lb == 0 &&
                    SafeArrayGetUBound(a, 1, &ub) == S_OK_ && ub == 5 && bytes_same;
        SafeArrayUnaccessData(a);
        say("BSTR to UI1 array holds raw bytes", same);
        BSTR back = nullptr;
        say("UI1 array back to BSTR", BstrFromVector(a, &back) == S_OK_ && bstr_bytes_are(back, expect, 6));
        SysFreeString(back);
    }
    VariantClear(&arr_out);
    BSTR source2 = SysAllocStringLen(text, 3);
    Array *vector = nullptr;
    say("VectorFromBstr", VectorFromBstr(source2, &vector) == S_OK_ && vector && vector->cDims == 1 &&
        vector->rgsabound[0].cElements == 6 && vector->cbElements == 1);
    if (vector) SafeArrayDestroy(vector);
    SysFreeString(source2);
    VariantClear(&str);
    Array *byref_source = SafeArrayCreateVector(VT_UI1, 0, 2);
    if (byref_source) {
        u8 pair[2] = {'x', 'y'};
        SafeArrayAccessData(byref_source, &data);
        memcpy(data, pair, 2);
        SafeArrayUnaccessData(byref_source);
        Array *byref_ptr = byref_source;
        Variant byref_array = {};
        byref_array.vt = VT_ARRAY | VT_UI1 | VT_BYREF;
        byref_array.byref = &byref_ptr;
        Variant byref_copy = make_int(9);
        say("VariantCopyInd byref UI1 array", VariantCopyInd(&byref_copy, &byref_array) == S_OK_ &&
            byref_copy.vt == (VT_ARRAY | VT_UI1) && byref_copy.parray && byref_copy.parray != (void *)byref_source);
        Variant byref_str = {};
        say("byref UI1 array to BSTR", VariantChangeType(&byref_str, &byref_array, 0, VT_BSTR) == S_OK_ &&
            byref_str.vt == VT_BSTR && bstr_bytes_are(byref_str.bstrVal, pair, 2));
        VariantClear(&byref_str);
        VariantClear(&byref_copy);
        SafeArrayDestroy(byref_source);
    }
    say("BstrFromVector null arg", BstrFromVector(nullptr, &direct) == E_INVALIDARG_);
    say("VectorFromBstr null arg", VectorFromBstr(nullptr, &vector) == E_INVALIDARG_);
    Array *ints_for_vector = SafeArrayCreateVector(VT_I4, 0, 1);
    say("BstrFromVector non-UI1 array", BstrFromVector(ints_for_vector, &direct) == DISP_E_TYPEMISMATCH_);
    SafeArrayDestroy(ints_for_vector);

    Variant copy = {};
    say("UI1 array to UI1 array copies", VariantChangeType(&copy, &array, 0, VT_ARRAY | VT_UI1) == S_OK_ &&
        copy.vt == (VT_ARRAY | VT_UI1) && copy.parray && copy.parray != array.parray);
    VariantClear(&copy);

    Array *int_array = SafeArrayCreateVector(VT_I4, 0, 2);
    Variant iarr = {};
    iarr.vt = VT_ARRAY | VT_I4;
    iarr.parray = int_array;
    Variant dest = make_int(9);
    // VariantChangeType's Microsoft documentation: arrays of one type cannot be converted to arrays of another.
    say("UI1 array to I1 array mismatch", VariantChangeType(&dest, &array, 0, VT_ARRAY | VT_I1) == DISP_E_TYPEMISMATCH_ &&
        dest.vt == VT_I4 && dest.lVal == 9);
    say("UI1 array to BSTR array mismatch", VariantChangeType(&dest, &array, 0, VT_ARRAY | VT_BSTR) == DISP_E_TYPEMISMATCH_);
    say("UI1 array to VARIANT array mismatch", VariantChangeType(&dest, &array, 0, VT_ARRAY | VT_VARIANT) == DISP_E_TYPEMISMATCH_);
    say("I4 array to R8 array mismatch", VariantChangeType(&dest, &iarr, 0, VT_ARRAY | VT_R8) == DISP_E_TYPEMISMATCH_);
    say("UI1 array to scalar mismatch", VariantChangeType(&dest, &array, 0, VT_I4) == DISP_E_TYPEMISMATCH_);
    say("UI1 array to NULL mismatch", VariantChangeType(&dest, &array, 0, VT_NULL) == DISP_E_TYPEMISMATCH_);
    say("UI1 array to EMPTY mismatch", VariantChangeType(&dest, &array, 0, VT_EMPTY) == DISP_E_TYPEMISMATCH_);
    Variant scalar = make_int(5);
    say("scalar to I4 array mismatch", VariantChangeType(&dest, &scalar, 0, VT_ARRAY | VT_I4) == DISP_E_TYPEMISMATCH_);
    Variant vec = {};
    vec.vt = VT_VECTOR | VT_UI1;
    vec.parray = bytes;
    say("VT_VECTOR to BSTR is bad type", VariantChangeType(&dest, &vec, 0, VT_BSTR) == DISP_E_BADVARTYPE_);
    VariantClear(&iarr);
    VariantClear(&array);

    void *fake_table[3] = {(void *)fake_query, (void *)fake_addref, (void *)fake_release};
    FakeUnknown fake = {fake_table};
    fake_addrefs = fake_releases = 0;
    Array *variants = SafeArrayCreateVector(VT_VARIANT, 0, 1);
    Variant element = {};
    element.vt = VT_UNKNOWN;
    element.punkVal = &fake;
    long idx = 0;
    SafeArrayPutElement(variants, &idx, &element);
    Variant holder = {};
    holder.vt = VT_ARRAY | VT_VARIANT;
    holder.parray = variants;
    Variant holder_copy = {};
    say("VariantCopy VARIANT array with object adds ref", VariantCopy(&holder_copy, &holder) == S_OK_ &&
        holder_copy.vt == (VT_ARRAY | VT_VARIANT) && holder_copy.parray && fake_addrefs == 2 && fake_releases == 0);
    say("VariantClear VARIANT array releases object", VariantClear(&holder_copy) == S_OK_ &&
        fake_addrefs == 2 && fake_releases == 1);
    say("VariantClear holder releases object", VariantClear(&holder) == S_OK_ && fake_releases == 2);
}

struct ComRecord {
    BSTR name;
    long value;
};
struct RecordInfo {
    void **vtable;
    u32 size;
    int refs;
    int get_size_calls;
    int clear_calls;
    int copy_calls;
    int init_calls;
};
static RecordInfo record_info;

static long __stdcall ri_query(RecordInfo *, const Guid *, void **out)
{
    if (out) *out = nullptr;
    return E_NOINTERFACE_;
}
static unsigned long __stdcall ri_addref(RecordInfo *info) { return (unsigned long)++info->refs; }
static unsigned long __stdcall ri_release(RecordInfo *info) { return (unsigned long)--info->refs; }
static long __stdcall ri_init(RecordInfo *info, void *pv)
{
    ++info->init_calls;
    u8 *p = (u8 *)pv;
    for (u32 i = 0; i < info->size; ++i) p[i] = 0;
    return S_OK_;
}
static long __stdcall ri_clear(RecordInfo *info, void *pv)
{
    ComRecord *r = (ComRecord *)pv;
    if (r->name) {
        SysFreeString(r->name);
        r->name = nullptr;
    }
    r->value = 0;
    ++info->clear_calls;
    return S_OK_;
}
static long __stdcall ri_copy(RecordInfo *info, void *from, void *to)
{
    ComRecord *s = (ComRecord *)from, *d = (ComRecord *)to;
    if (d->name) {
        SysFreeString(d->name);
        d->name = nullptr;
    }
    d->name = s->name ? SysAllocStringLen(s->name, SysStringLen(s->name)) : nullptr;
    d->value = s->value;
    ++info->copy_calls;
    return S_OK_;
}
static long __stdcall ri_guid(RecordInfo *, Guid *out)
{
    if (out) {
        u8 *p = (u8 *)out;
        for (int i = 0; i < 16; ++i) p[i] = 0;
    }
    return S_OK_;
}
static long __stdcall ri_name(RecordInfo *, BSTR *out)
{
    if (out) *out = nullptr;
    return S_OK_;
}
static long __stdcall ri_getsize(RecordInfo *info, u32 *out)
{
    ++info->get_size_calls;
    if (out) *out = info->size;
    return S_OK_;
}
static long __stdcall ri_unimpl()
{
    return E_NOTIMPL_;
}
static void *record_vtable[19] = {
    (void *)ri_query, (void *)ri_addref, (void *)ri_release, (void *)ri_init, (void *)ri_clear,
    (void *)ri_copy, (void *)ri_guid, (void *)ri_name, (void *)ri_getsize, (void *)ri_unimpl,
    (void *)ri_unimpl, (void *)ri_unimpl, (void *)ri_unimpl, (void *)ri_unimpl, (void *)ri_unimpl,
    (void *)ri_unimpl, (void *)ri_unimpl, (void *)ri_unimpl, (void *)ri_unimpl,
};

static void safe_array_record()
{
    record_info.vtable = record_vtable;
    record_info.size = sizeof(ComRecord);
    record_info.refs = record_info.get_size_calls = record_info.clear_calls = 0;
    record_info.copy_calls = record_info.init_calls = 0;
    Bound bounds = {2, 0};
    say("CreateEx VT_RECORD needs record info", SafeArrayCreateEx(VT_RECORD, 1, &bounds, nullptr) == nullptr &&
        SafeArrayCreate(VT_RECORD, 1, &bounds) == nullptr);
    Array *sa = SafeArrayCreateEx(VT_RECORD, 1, &bounds, &record_info);
    say("CreateEx VT_RECORD", sa && (sa->fFeatures & FADF_RECORD) && sa->cbElements == sizeof(ComRecord) &&
        record_info.get_size_calls == 1 && record_info.refs == 1 && record_info.init_calls == 0);
    if (!sa) return;
    VARTYPE vt = 0;
    say("record array vartype and elemsize", SafeArrayGetVartype(sa, &vt) == S_OK_ && vt == VT_RECORD &&
        SafeArrayGetElemsize(sa) == sizeof(ComRecord));
    void *got_info = nullptr;
    say("SafeArrayGetRecordInfo", SafeArrayGetRecordInfo(sa, &got_info) == S_OK_ &&
        got_info == (void *)&record_info && record_info.refs == 2);
    ri_release(&record_info);

    ComRecord r1 = {};
    r1.name = alloc_ascii("one");
    r1.value = 11;
    ComRecord r2 = {};
    r2.name = alloc_ascii("two");
    r2.value = 22;
    long i0 = 0, i1 = 1, bad = 5;
    say("record put", SafeArrayPutElement(sa, &i0, &r1) == S_OK_ && SafeArrayPutElement(sa, &i1, &r2) == S_OK_ &&
        record_info.copy_calls == 2 && record_info.refs == 1);
    ComRecord got1 = {};
    say("record get", SafeArrayGetElement(sa, &i0, &got1) == S_OK_ && got1.value == 11 && got1.name &&
        got1.name != r1.name && bstr_is(got1.name, "one") && record_info.copy_calls == 3 && record_info.refs == 1);
    SysFreeString(got1.name);
    SysFreeString(r1.name);
    SysFreeString(r2.name);
    say("record put null value", SafeArrayPutElement(sa, &i0, nullptr) == E_INVALIDARG_);
    say("record get null value", SafeArrayGetElement(sa, &i0, nullptr) == E_INVALIDARG_);
    say("record bad index", SafeArrayPutElement(sa, &bad, &r1) == DISP_E_BADINDEX_ &&
        SafeArrayGetElement(sa, &bad, &got1) == DISP_E_BADINDEX_);
    Array *ints = SafeArrayCreateVector(VT_I4, 0, 1);
    void *tmp = nullptr;
    say("GetRecordInfo on non-record", SafeArrayGetRecordInfo(ints, &tmp) == E_INVALIDARG_ &&
        SafeArrayGetRecordInfo(nullptr, &tmp) == E_INVALIDARG_ && SafeArraySetRecordInfo(ints, &record_info) == E_INVALIDARG_ &&
        SafeArraySetRecordInfo(nullptr, &record_info) == E_INVALIDARG_);
    SafeArrayDestroy(ints);

    int copies_before = record_info.copy_calls;
    Array *copy = nullptr;
    say("record array copy", SafeArrayCopy(sa, &copy) == S_OK_ && copy && copy != sa &&
        record_info.copy_calls == copies_before + 2 && record_info.refs == 2);
    if (copy) {
        ComRecord c0 = {};
        bool got = SafeArrayGetElement(copy, &i0, &c0) == S_OK_ && c0.value == 11 && bstr_is(c0.name, "one");
        SysFreeString(c0.name);
        ComRecord r3 = {};
        r3.name = alloc_ascii("changed");
        r3.value = 99;
        SafeArrayPutElement(copy, &i0, &r3);
        SysFreeString(r3.name);
        ComRecord orig0 = {};
        SafeArrayGetElement(sa, &i0, &orig0);
        bool independent = orig0.value == 11 && bstr_is(orig0.name, "one");
        SysFreeString(orig0.name);
        say("record array copy is deep", got && independent);
        int clears_before = record_info.clear_calls;
        say("record array copy destroy clears and releases", SafeArrayDestroy(copy) == S_OK_ &&
            record_info.clear_calls == clears_before + 2 && record_info.refs == 1);
    }

    Array *target = SafeArrayCreateEx(VT_RECORD, 1, &bounds, &record_info);
    if (target) {
        ComRecord t1 = {};
        t1.name = alloc_ascii("old");
        t1.value = 5;
        SafeArrayPutElement(target, &i0, &t1);
        SysFreeString(t1.name);
        int clears_before = record_info.clear_calls;
        int copies_before2 = record_info.copy_calls;
        say("record CopyData", SafeArrayCopyData(sa, target) == S_OK_ &&
            record_info.clear_calls == clears_before && record_info.copy_calls == copies_before2 + 2);
        ComRecord tgot = {};
        say("record CopyData values", SafeArrayGetElement(target, &i1, &tgot) == S_OK_ && tgot.value == 22 &&
            bstr_is(tgot.name, "two"));
        SysFreeString(tgot.name);
        int clears_before2 = record_info.clear_calls;
        say("record target destroy", SafeArrayDestroy(target) == S_OK_ &&
            record_info.clear_calls == clears_before2 + 2 && record_info.refs == 1);
    }

    Bound three = {3, 0};
    Array *red = SafeArrayCreateEx(VT_RECORD, 1, &three, &record_info);
    if (red) {
        ComRecord rv = {};
        rv.name = alloc_ascii("x");
        rv.value = 1;
        for (long i = 0; i < 3; ++i) SafeArrayPutElement(red, &i, &rv);
        SysFreeString(rv.name);
        int clears_before = record_info.clear_calls;
        Bound one = {1, 0};
        say("record Redim shrink clears removed", SafeArrayRedim(red, &one) == S_OK_ &&
            record_info.clear_calls == clears_before + 2);
        say("record Redim keeps remaining", SafeArrayGetUBound(red, 1, &i1) == S_OK_ && i1 == 0);
        int clears_before2 = record_info.clear_calls;
        say("record Redim destroy clears one", SafeArrayDestroy(red) == S_OK_ &&
            record_info.clear_calls == clears_before2 + 1 && record_info.refs == 1);
    }

    Array *data_arr = SafeArrayCreateEx(VT_RECORD, 1, &bounds, &record_info);
    if (data_arr) {
        ComRecord rv = {};
        rv.name = alloc_ascii("y");
        rv.value = 3;
        SafeArrayPutElement(data_arr, &i0, &rv);
        SysFreeString(rv.name);
        int clears_before = record_info.clear_calls;
        say("record DestroyData clears", SafeArrayDestroyData(data_arr) == S_OK_ &&
            record_info.clear_calls == clears_before + 2 && data_arr->pvData == nullptr);
        int refs_before = record_info.refs;
        say("record DestroyDescriptor releases info", SafeArrayDestroyDescriptor(data_arr) == S_OK_ &&
            refs_before == 2 && record_info.refs == 1);
    }

    Array *manual = nullptr;
    if (SafeArrayAllocDescriptorEx(VT_RECORD, 1, &manual) == S_OK_ && manual) {
        bool empty = (manual->fFeatures & FADF_RECORD) != 0 && manual->cbElements == 0 && manual->pvData == nullptr;
        int refs_before = record_info.refs;
        say("AllocDescriptorEx VT_RECORD starts empty", empty);
        say("SetRecordInfo AddRef", SafeArraySetRecordInfo(manual, &record_info) == S_OK_ &&
            record_info.refs == refs_before + 1);
        say("SetRecordInfo same pointer keeps one ref", SafeArraySetRecordInfo(manual, &record_info) == S_OK_ &&
            record_info.refs == refs_before + 1);
        void *info_out = nullptr;
        say("GetRecordInfo after set", SafeArrayGetRecordInfo(manual, &info_out) == S_OK_ &&
            info_out == (void *)&record_info && record_info.refs == refs_before + 2);
        ri_release(&record_info);
        SafeArrayDestroyDescriptor(manual);
        say("DestroyDescriptor releases SetRecordInfo ref", record_info.refs == refs_before);
    }
    static RecordInfo second_info;
    second_info.vtable = record_vtable;
    second_info.size = sizeof(ComRecord);
    second_info.refs = second_info.get_size_calls = second_info.clear_calls = second_info.copy_calls = 0;
    Array *manual2 = nullptr;
    if (SafeArrayAllocDescriptorEx(VT_RECORD, 1, &manual2) == S_OK_ && manual2) {
        SafeArraySetRecordInfo(manual2, &record_info);
        int info_refs = record_info.refs;
        SafeArraySetRecordInfo(manual2, &second_info);
        bool swapped = record_info.refs == info_refs - 1 && second_info.refs == 1;
        SafeArraySetRecordInfo(manual2, &record_info);
        swapped = swapped && second_info.refs == 0 && record_info.refs == info_refs;
        say("SetRecordInfo releases old and AddRefs new", swapped);
        SafeArrayDestroyDescriptor(manual2);
        say("SetRecordInfo cleanup", record_info.refs == info_refs - 1);
    }

    int vec_refs = record_info.refs;
    Array *record_vector = SafeArrayCreateVectorEx(VT_RECORD, 0, 1, &record_info);
    say("SafeArrayCreateVectorEx VT_RECORD", record_vector && (record_vector->fFeatures & FADF_RECORD) &&
        (record_vector->fFeatures & FADF_FIXEDSIZE) && record_vector->cbElements == sizeof(ComRecord) &&
        record_info.refs == vec_refs + 1);
    if (record_vector) {
        say("record vector destroy", SafeArrayDestroy(record_vector) == S_OK_ && record_info.refs == vec_refs);
    }
    Variant var = {};
    var.vt = VT_ARRAY | VT_RECORD;
    var.parray = sa;
    Variant var_copy = {};
    int copies_b = record_info.copy_calls;
    say("VariantCopy ARRAY|RECORD", VariantCopy(&var_copy, &var) == S_OK_ && var_copy.vt == (VT_ARRAY | VT_RECORD) &&
        var_copy.parray && var_copy.parray != var.parray && record_info.copy_calls == copies_b + 2 && record_info.refs == 2);
    int clears_b = record_info.clear_calls;
    say("VariantClear ARRAY|RECORD clears records", VariantClear(&var_copy) == S_OK_ &&
        record_info.clear_calls == clears_b + 2 && record_info.refs == 1);
    say("VariantClear original ARRAY|RECORD", VariantClear(&var) == S_OK_ && record_info.refs == 0 &&
        record_info.clear_calls == clears_b + 4);
}

struct DispObj {
    void **vtable;
    int mode;
    int calls;
    u32 seen_lcid;
    u16 seen_flags;
    long seen_dispid;
    int refs;
};

static long __stdcall disp_query(DispObj *, const Guid *, void **out)
{
    if (out) *out = nullptr;
    return E_NOINTERFACE_;
}
static unsigned long __stdcall disp_addref(DispObj *o) { return (unsigned long)++o->refs; }
static unsigned long __stdcall disp_release(DispObj *o) { return (unsigned long)--o->refs; }
static long __stdcall disp_unimpl()
{
    return E_NOTIMPL_;
}
static long __stdcall disp_invoke(DispObj *self, long dispid, const Guid *riid, u32 lcid, u16 flags, void *params,
                                  Variant *result, void *excep, u32 *argerr)
{
    (void)params;
    (void)excep;
    (void)argerr;
    ++self->calls;
    self->seen_dispid = dispid;
    self->seen_lcid = lcid;
    self->seen_flags = flags;
    bool iid_null = riid != nullptr;
    if (riid) {
        const u8 *p = (const u8 *)riid;
        for (int i = 0; i < 16; ++i) if (p[i]) iid_null = false;
    }
    if (!iid_null || dispid != 0 || !(flags & 2) || !result) return DISP_E_TYPEMISMATCH_;
    switch (self->mode) {
    case 0:
        result->vt = VT_I4;
        result->lVal = 42;
        return S_OK_;
    case 1: {
        u16 text[] = {'h', 'i', 0};
        result->vt = VT_BSTR;
        result->bstrVal = SysAllocString(text);
        return S_OK_;
    }
    case 2:
        return DISP_E_MEMBERNOTFOUND_;
    case 3:
        return E_FAIL_;
    case 4:
        result->vt = VT_I4;
        result->lVal = 7;
        return S_OK_;
    case 5:
        result->vt = VT_DISPATCH;
        result->pdispVal = self;
        disp_addref(self);
        return S_OK_;
    default:
        return DISP_E_TYPEMISMATCH_;
    }
}
static void *disp_vtable[7] = {
    (void *)disp_query, (void *)disp_addref, (void *)disp_release, (void *)disp_unimpl,
    (void *)disp_unimpl, (void *)disp_unimpl, (void *)disp_invoke,
};

static void variant_dispatch()
{
    DispObj obj = {disp_vtable, 0, 0, 0, 0, 0, 10};
    Variant v = {};
    v.vt = VT_DISPATCH;
    v.pdispVal = &obj;
    Variant out = make_int(9);
    say("dispatch default property to BSTR", VariantChangeTypeEx(&out, &v, 0x0409, 0, VT_BSTR) == S_OK_ &&
        out.vt == VT_BSTR && bstr_is(out.bstrVal, "42") && obj.calls == 1 && obj.seen_dispid == 0 &&
        obj.seen_flags == 2 && obj.seen_lcid == 0x0409);
    VariantClear(&out);
    obj.mode = 1;
    obj.calls = 0;
    say("dispatch default BSTR property", VariantChangeType(&out, &v, 0, VT_BSTR) == S_OK_ &&
        bstr_is(out.bstrVal, "hi") && obj.calls == 1 && obj.seen_dispid == 0 && (obj.seen_flags & 2));
    VariantClear(&out);
    Variant inplace = {};
    inplace.vt = VT_DISPATCH;
    inplace.pdispVal = &obj;
    obj.mode = 4;
    obj.calls = 0;
    say("dispatch in-place to I4", VariantChangeType(&inplace, &inplace, 0, VT_I4) == S_OK_ &&
        inplace.vt == VT_I4 && inplace.lVal == 7 && obj.calls == 1);
    obj.mode = 0;
    obj.calls = 0;
    out = make_int(9);
    say("dispatch default property to DECIMAL", VariantChangeType(&out, &v, 0, VT_DECIMAL) == S_OK_ &&
        decimal_is(&out, 0, 0, 0, 0, 42));
    obj.mode = 2;
    obj.calls = 0;
    out = make_int(9);
    say("dispatch member not found propagates", VariantChangeType(&out, &v, 0, VT_I4) == DISP_E_MEMBERNOTFOUND_ &&
        out.vt == VT_I4 && out.lVal == 9 && obj.calls == 1);
    obj.mode = 3;
    obj.calls = 0;
    say("dispatch E_FAIL becomes type mismatch", VariantChangeType(&out, &v, 0, VT_I4) == DISP_E_TYPEMISMATCH_ &&
        obj.calls == 1);
    obj.mode = 0;
    obj.calls = 0;
    say("VARIANT_NOVALUEPROP blocks object coercion", VariantChangeType(&out, &v, VARIANT_NOVALUEPROP, VT_I4) ==
        DISP_E_TYPEMISMATCH_ && obj.calls == 0 && out.lVal == 9);
    Variant null_disp = {};
    null_disp.vt = VT_DISPATCH;
    null_disp.pdispVal = nullptr;
    say("null dispatch pointer is bad type", VariantChangeType(&out, &null_disp, 0, VT_I4) == DISP_E_BADVARTYPE_ &&
        out.lVal == 9);
    null_disp.pdispVal = (void *)0x1234;
    say("unreadable dispatch pointer is type mismatch", VariantChangeType(&out, &null_disp, 0, VT_I4) ==
        DISP_E_TYPEMISMATCH_ && out.lVal == 9);
    void *bogus[7] = {};
    bogus[6] = (void *)0x1234;
    struct BadDisp { void **vtable; } bad = {bogus};
    null_disp.pdispVal = &bad;
    say("dispatch with non-guest vtable is type mismatch", VariantChangeType(&out, &null_disp, 0, VT_I4) ==
        DISP_E_TYPEMISMATCH_ && out.lVal == 9);
    void *unknown_table[3] = {(void *)fake_query, (void *)fake_addref, (void *)fake_release};
    FakeUnknown unknown = {unknown_table};
    Variant u = {};
    u.vt = VT_UNKNOWN;
    u.punkVal = &unknown;
    say("VT_UNKNOWN does not coerce", VariantChangeType(&out, &u, 0, VT_I4) == DISP_E_TYPEMISMATCH_ && out.lVal == 9);
    obj.mode = 5;
    obj.calls = 0;
    say("dispatch cycle stops with type mismatch", VariantChangeType(&out, &v, 0, VT_I4) == DISP_E_TYPEMISMATCH_ &&
        obj.calls == 8 && out.lVal == 9);
    DispObj copy_obj = {disp_vtable, 0, 0, 0, 0, 0, 1};
    Variant dv = {};
    dv.vt = VT_DISPATCH;
    dv.pdispVal = &copy_obj;
    Variant dcopy = make_int(9);
    say("VariantCopy DISPATCH adds ref", VariantCopy(&dcopy, &dv) == S_OK_ && dcopy.vt == VT_DISPATCH &&
        dcopy.pdispVal == &copy_obj && copy_obj.refs == 2);
    say("VariantClear DISPATCH releases", VariantClear(&dcopy) == S_OK_ && copy_obj.refs == 1);
}

static void forged_vtables()
{
    void *bad_add_table[3] = {(void *)fake_query, (void *)0x1234, (void *)fake_release};
    FakeUnknown bad_add = {bad_add_table};
    Variant src = {};
    src.vt = VT_UNKNOWN;
    src.punkVal = &bad_add;
    Variant dest = make_int(9);
    say("VariantCopy rejects forged AddRef slot", VariantCopy(&dest, &src) == E_INVALIDARG_ && dest.vt == VT_I4 &&
        dest.lVal == 9);

    void *bad_release_table[3] = {(void *)fake_query, (void *)fake_addref, (void *)0x1234};
    FakeUnknown bad_release = {bad_release_table};
    Variant held = {};
    held.vt = VT_UNKNOWN;
    held.punkVal = &bad_release;
    say("VariantClear rejects forged Release slot", VariantClear(&held) == E_INVALIDARG_ && held.vt == VT_UNKNOWN &&
        held.punkVal == &bad_release);
    held.punkVal = (void *)0x1234;
    say("VariantClear rejects unreadable object", VariantClear(&held) == E_INVALIDARG_ && held.vt == VT_UNKNOWN);

    Array *unknowns = SafeArrayCreateVector(VT_UNKNOWN, 0, 1);
    if (unknowns) {
        long index = 0;
        say("SafeArrayPutElement rejects forged AddRef slot", SafeArrayPutElement(unknowns, &index, &bad_add) == E_INVALIDARG_);
        SafeArrayDestroy(unknowns);
    }
    void *bad_size_vtable[19];
    for (int i = 0; i < 19; ++i) bad_size_vtable[i] = record_vtable[i];
    bad_size_vtable[8] = (void *)0x1234;
    RecordInfo bad_record = {};
    bad_record.vtable = bad_size_vtable;
    bad_record.size = sizeof(ComRecord);
    bad_record.refs = 1;
    Bound bounds = {1, 0};
    say("SafeArrayCreateEx rejects forged GetSize slot", SafeArrayCreateEx(VT_RECORD, 1, &bounds, &bad_record) == nullptr);
    say("SafeArrayCreateEx rejects unreadable RecordInfo", SafeArrayCreateEx(VT_RECORD, 1, &bounds, (void *)0x1234) == nullptr);
}

