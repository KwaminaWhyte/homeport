// What a compiler's library does for __try and catch, written from the documented layouts. Test programs only.
#include "tiny_windows.h"

extern "C" {
int _fltused;
#pragma function(memset, memcpy)
void *__cdecl memset(void *to, int value, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = (char)value; return to; }
void *__cdecl memcpy(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = ((const char *)from)[i]; return to; }

// Variables with a copy per thread.
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) char tls_first = 0;
__declspec(allocate(".tls$ZZZ")) char tls_last = 0;
u32 _tls_index;
struct TlsDirectory { char *first, *last; u32 *index; void **callbacks; u32 zeros, flags; };
static void *no_callbacks[1];
extern const TlsDirectory _tls_used = {&tls_first, &tls_last, &_tls_index, no_callbacks, 0, 0};
}
#pragma comment(linker, "/include:__tls_used")
__asm__(".globl __tls_array\n__tls_array = 0x2c\n");

extern "C" __declspec(naked, noinline) u32 __cdecl call_in_frame(void *, void *)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov eax, [esp + 20]
        mov ebp, [esp + 24]
        call eax
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
extern "C" __declspec(naked, noinline) void __cdecl jump_in_frame(void *, void *)
{
    __asm {
        mov eax, [esp + 4]
        mov ebp, [esp + 8]
        jmp eax
    }
}
extern "C" __declspec(naked, noinline) void __cdecl jump_with_stack(void *, void *, void *)
{
    __asm {
        mov eax, [esp + 4]
        mov ebp, [esp + 8]
        mov esp, [esp + 12]
        jmp eax
    }
}

struct Scope { int parent; void *filter, *handler; };
struct TryFrame { TryFrame *next; void *handler; Scope *scopes; int level; u32 frame; };

static void leave_scopes(TryFrame *f, int stop)
{
    while (f->level != -1 && f->level != stop) {
        Scope &s = f->scopes[f->level];
        f->level = s.parent;
        if (!s.filter) call_in_frame(s.handler, &f->frame);
    }
}
extern "C" int __cdecl _except_handler3(Record *record, TryFrame *f, void *context, void *)
{
    if (record->flags & 6) {
        leave_scopes(f, -1);
        return 1;
    }
    void *pointers[2] = {record, context};
    ((void **)f)[-1] = pointers;
    for (int i = f->level; i != -1; i = f->scopes[i].parent) {
        if (!f->scopes[i].filter) continue;
        int answer = (int)call_in_frame(f->scopes[i].filter, &f->frame);
        if (answer < 0) return 0;
        if (!answer) continue;
        RtlUnwind(f, nullptr, record, nullptr);
        leave_scopes(f, i);
        f->level = f->scopes[i].parent;
        jump_in_frame(f->scopes[i].handler, &f->frame);
    }
    return 1;
}

struct TypeInfo { void *table, *spare; char name[1]; };
struct Catchable { u32 flags; TypeInfo *type; int offset, vbtable, vboffset; u32 size; void *copy; };
struct CatchableList { int count; Catchable *types[1]; };
struct ThrowInfo { u32 flags; void *destroy, *forward; CatchableList *list; };
struct CatchBlock { u32 flags; TypeInfo *type; int object; void *code; };
struct TryBlock { int low, high, catch_high, count; CatchBlock *catches; };
struct UnwindStep { int to; void *code; };
struct FuncInfo { u32 magic; int states; UnwindStep *steps; int try_count; TryBlock *tries; };
struct CatchFrame { CatchFrame *next; void *handler; int state; u32 frame; };

extern "C" const void *type_info_table[1] __asm__("??_7type_info@@6B@") = {nullptr};
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static void unwind_states(FuncInfo *info, CatchFrame *f, int stop)
{
    while (f->state != -1 && f->state != stop) {
        UnwindStep &s = info->steps[f->state];
        f->state = s.to;
        if (s.code) call_in_frame(s.code, &f->frame);
    }
}
extern "C" int __cdecl handle_cpp(FuncInfo *info, Record *record, CatchFrame *f)
{
    if (record->flags & 6) {
        unwind_states(info, f, -1);
        return 1;
    }
    if (record->code != 0xe06d7363) return 1;
    CatchableList *list = ((ThrowInfo *)record->info[2])->list;
    for (int t = 0; t < info->try_count; ++t) {
        TryBlock &block = info->tries[t];
        if (f->state < block.low || f->state > block.high) continue;
        for (int i = 0; i < block.count; ++i) {
            CatchBlock &c = block.catches[i];
            Catchable *match = nullptr;
            for (int k = 0; c.type && k < list->count && !match; ++k) {
                if (same(c.type->name, list->types[k]->type->name)) match = list->types[k];
            }
            if (c.type && !match) continue;
            if (match && c.object) {
                char *object = (char *)record->info[1] + match->offset, *place = (char *)&f->frame + c.object;
                if (c.flags & 8) *(char **)place = object;
                else memcpy(place, object, match->size);
            }
            RtlUnwind(f, nullptr, record, nullptr);
            unwind_states(info, f, block.low);
            f->state = block.high + 1;
            void *stack = ((void **)f)[-1]; // the catch block puts its own here while it runs
            void *next = (void *)call_in_frame(c.code, &f->frame);
            ((void **)f)[-1] = stack;
            jump_with_stack(next, &f->frame, stack);
        }
    }
    return 1;
}
extern "C" __declspec(naked) void __cdecl __CxxFrameHandler3()
{
    __asm {
        push [esp + 8]
        push [esp + 8]
        push eax
        call handle_cpp
        add esp, 12
        ret
    }
}
extern "C" __declspec(noreturn) void __stdcall _CxxThrowException(void *object, ThrowInfo *info)
{
    const u32 arguments[] = {0x19930520, (u32)object, (u32)info};
    RaiseException(0xe06d7363, 1, 3, arguments);
    for (;;) {}
}

// Begins with the instructions of Microsoft's, which the converter knows it by.
extern "C" __declspec(naked) int __cdecl set_jump(u32 *)
{
    __asm {
        mov edx, [esp + 4]
        mov [edx], ebp
        mov [edx + 4], ebx
        mov [edx + 8], edi
        mov [edx + 12], esi
        mov [edx + 16], esp
        mov eax, [esp]
        mov [edx + 20], eax
        xor eax, eax
        ret
    }
}
extern "C" __declspec(naked) void __cdecl long_jump(u32 *, int)
{
    __asm {
        mov edx, [esp + 4]
        mov eax, [esp + 8]
        mov ebp, [edx]
        mov ebx, [edx + 4]
        mov edi, [edx + 8]
        mov esi, [edx + 12]
        mov esp, [edx + 16]
        add esp, 4
        jmp dword ptr [edx + 20]
    }
}
