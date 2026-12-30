/* What Microsoft's Direct3D 12 headers use from Windows' own: the notes on arguments and the spellings of the
 * interface compiler. They mean nothing to this compiler, so most of them are empty. */
#ifndef __RPCNDR_H_VERSION__
#define __RPCNDR_H_VERSION__ 500
#include <windows.h>
#include <unknwn.h>

typedef void *RPC_IF_HANDLE;
typedef GUID UUID;
#ifndef KIT_LUID_DEFINED /* the kit's d3d9.h has it too */
#define KIT_LUID_DEFINED
typedef struct _LUID {
    DWORD LowPart;
    LONG HighPart;
} LUID, *PLUID;
#endif
#ifndef EXTERN_C
#ifdef __cplusplus
#define EXTERN_C extern "C"
#else
#define EXTERN_C extern
#endif
#endif
#ifndef MIDL_INTERFACE
#define MIDL_INTERFACE(id) struct
#endif
#ifndef DECLSPEC_UUID
#define DECLSPEC_UUID(id)
#endif
#ifndef DECLSPEC_SELECTANY /* one of several definitions is enough, as in the d3dx12 headers */
#define DECLSPEC_SELECTANY __attribute__((weak))
#endif
#ifndef DECLSPEC_NOVTABLE
#define DECLSPEC_NOVTABLE
#endif
#ifndef BEGIN_INTERFACE
#define BEGIN_INTERFACE
#define END_INTERFACE
#endif
#ifndef CONST_VTBL
#define CONST_VTBL const
#endif

#ifndef _In_
#define _In_
#define _In_opt_
#define _In_z_
#define _Inout_
#define _Inout_opt_
#define _Out_
#define _Out_opt_
#define _In_reads_(n)
#define _In_reads_opt_(n)
#define _Out_writes_(n)
#define _Out_writes_opt_(n)
#endif
#ifndef _In_range_
#define _In_range_(low, high)
#define _In_count_(n)
#define _In_opt_count_(n)
#define _In_reads_bytes_(n)
#define _In_reads_bytes_opt_(n)
#define _Inout_updates_bytes_(n)
#define _Out_writes_bytes_(n)
#define _Out_writes_bytes_opt_(n)
#define _Field_size_(n)
#define _Field_size_full_(n)
#define _Field_size_bytes_full_(n)
#define _Field_size_bytes_full_opt_(n)
#define _Outptr_opt_result_bytebuffer_(n)
#define _Outptr_opt_result_maybenull_
#define _Inexpressible_(n)
#define _Always_(note)
#endif
#ifndef _COM_Outptr_
#define _COM_Outptr_
#define _COM_Outptr_opt_
#define _COM_Outptr_opt_result_maybenull_
#endif
#ifndef _Check_return_
#define _Check_return_
#endif
/* The operators on sets of flags. */
#ifndef DEFINE_ENUM_FLAG_OPERATORS
#ifdef __cplusplus
#define DEFINE_ENUM_FLAG_OPERATORS(T) extern "C++" { \
    inline constexpr T operator|(T a, T b) { return T((unsigned)a | (unsigned)b); } \
    inline constexpr T operator&(T a, T b) { return T((unsigned)a & (unsigned)b); } \
    inline constexpr T operator^(T a, T b) { return T((unsigned)a ^ (unsigned)b); } \
    inline constexpr T operator~(T a) { return T(~(unsigned)a); } \
    inline T &operator|=(T &a, T b) { return a = a | b; } \
    inline T &operator&=(T &a, T b) { return a = a & b; } \
    inline T &operator^=(T &a, T b) { return a = a ^ b; } }
#else
#define DEFINE_ENUM_FLAG_OPERATORS(T)
#endif
#endif
#endif
