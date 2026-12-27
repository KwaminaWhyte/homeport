// COM startup, task memory, guest BSTRs, variants and safe arrays.
#include "bridge.h"

#include <unordered_set>

static std::unordered_set<uint32_t> task_blocks;

static void bridge_CoTaskMemAlloc(Cpu *c)
{
    uint32_t size = argument(c, 0), block = guest_alloc(size);
    if (block) task_blocks.insert(block);
    finish(c, block, 1);
}
static void bridge_CoTaskMemRealloc(Cpu *c)
{
    uint32_t old = argument(c, 0), size = argument(c, 1);
    if (!old) {
        uint32_t block = guest_alloc(size);
        if (block) task_blocks.insert(block);
        return finish(c, block, 2);
    }
    if (!task_blocks.count(old)) return finish(c, 0, 2);
    if (!size) {
        task_blocks.erase(old);
        guest_free(old);
        return finish(c, 0, 2);
    }
    uint32_t before = guest_size(old), block = guest_alloc(size);
    if (!block) return finish(c, 0, 2);
    std::memcpy(&M8(block), &M8(old), size < before ? size : before);
    task_blocks.erase(old);
    guest_free(old);
    task_blocks.insert(block);
    finish(c, block, 2);
}
static void bridge_CoTaskMemFree(Cpu *c)
{
    uint32_t block = argument(c, 0);
    if (block && task_blocks.erase(block)) guest_free(block);
    finish(c, 0, 1);
}

// BSTRs are allocated in the program's own heap; the byte count sits in the four bytes before the text.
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
static void bridge_SysAllocStringLen(Cpu *c)
{
    finish(c, allocate_bstr(argument(c, 0), argument(c, 1)), 2);
}
static void bridge_SysAllocString(Cpu *c)
{
    uint32_t text = argument(c, 0);
    if (!text) return finish(c, 0, 1);
    uint32_t length = 0;
    while (M16(text + length * 2)) ++length;
    finish(c, allocate_bstr(text, length), 1);
}
static void bridge_SysFreeString(Cpu *c)
{
    uint32_t text = argument(c, 0);
    if (text >= 4) guest_free(text - 4);
    finish(c, 0, 1);
}
static void bridge_SysStringLen(Cpu *c)
{
    uint32_t text = argument(c, 0);
    finish(c, text ? M32(text - 4) / 2 : 0, 1);
}

static void bridge_CoInitializeSecurity(Cpu *c) { finish(c, 0, 9); }
static void bridge_CoSetProxyBlanket(Cpu *c) { finish(c, 0, 8); }

static void bridge_VariantInit(Cpu *c)
{
    if (argument(c, 0)) std::memset(&M8(argument(c, 0)), 0, 16);
    finish(c, 0, 1);
}
static void bridge_VariantClear(Cpu *c)
{
    if (argument(c, 0)) std::memset(&M8(argument(c, 0)), 0, 16);
    finish(c, 0, 1);
}
static void bridge_VariantChangeType(Cpu *c)
{
    if (argument(c, 0)) std::memset(&M8(argument(c, 0)), 0, 16);
    finish(c, 0x80004001u, 4); // E_NOTIMPL
}
static void bridge_VarI8FromStr(Cpu *c)
{
    if (argument(c, 3)) M64(argument(c, 3)) = 0;
    finish(c, 0x80004001u, 4);
}
static void bridge_CreateErrorInfo(Cpu *c)
{
    if (argument(c, 0)) M32(argument(c, 0)) = 0;
    finish(c, 0x80004001u, 1);
}
static void bridge_SetErrorInfo(Cpu *c) { finish(c, 0, 2); }
static void bridge_GetErrorInfo(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    finish(c, 1, 2); // S_FALSE: no error info
}

template <int Args, uint32_t Result = 0> static void stub(Cpu *c) { finish(c, Result, Args); }
template <int Args, int OutArg> static void fail_out(Cpu *c)
{
    if (argument(c, OutArg)) M32(argument(c, OutArg)) = 0;
    finish(c, 0x80070057u, Args); // E_INVALIDARG
}
template <int Args> static void fail(Cpu *c) { finish(c, 0x80070057u, Args); }

BRIDGE_TABLE(guest_bridge_ole) {
    CALL(CoInitialize), CALL(CoInitializeEx), CALL(CoUninitialize), CALL(CoCreateInstance),
    OWN(CoTaskMemAlloc), OWN(CoTaskMemRealloc), OWN(CoTaskMemFree),
    OWN(CoInitializeSecurity), OWN(CoSetProxyBlanket),
    OWN(SysAllocString), OWN(SysAllocStringLen), OWN(SysFreeString), OWN(SysStringLen),
    OWN(VariantInit), OWN(VariantClear), OWN(VariantChangeType), OWN(VarI8FromStr),
    OWN(CreateErrorInfo), OWN(SetErrorInfo), OWN(GetErrorInfo),
    {"SafeArrayCreate", stub<3>}, {"SafeArrayCreateEx", stub<4>}, {"SafeArrayCreateVector", stub<3>},
    {"SafeArrayCreateVectorEx", stub<4>}, {"SafeArrayDestroy", stub<1>}, {"SafeArrayDestroyData", stub<1>},
    {"SafeArrayDestroyDescriptor", stub<1>}, {"SafeArrayGetDim", stub<1>}, {"SafeArrayGetElemsize", stub<1>},
    {"SafeArrayGetLBound", fail_out<3, 2>}, {"SafeArrayGetUBound", fail_out<3, 2>},
    {"SafeArrayGetElement", fail_out<3, 2>}, {"SafeArrayPutElement", fail<3>},
    {"SafeArrayAccessData", fail_out<2, 1>}, {"SafeArrayUnaccessData", fail<1>},
    {"SafeArrayLock", fail<1>}, {"SafeArrayUnlock", fail<1>},
    {"SafeArrayCopy", fail_out<2, 1>}, {"SafeArrayCopyData", fail<2>}, {"SafeArrayRedim", fail<2>},
    {"SafeArrayPtrOfIndex", fail_out<3, 2>}, {"SafeArrayAllocDescriptor", fail_out<2, 1>},
    {"SafeArrayAllocDescriptorEx", fail_out<3, 2>}, {"SafeArrayAllocData", fail<1>},
    {"SafeArrayGetVartype", fail_out<2, 1>}, {"SafeArrayGetIID", fail_out<2, 1>},
    {"SafeArraySetIID", fail<2>}, {"SafeArrayGetRecordInfo", fail_out<2, 1>},
    {"SafeArraySetRecordInfo", fail<2>}, {nullptr, nullptr},
};
