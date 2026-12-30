// Exceptions as Delphi's and C++Builder's compilers build them: a frame of three words whose handler begins with a jump into the
// library, which goes on right behind that jump, or by a list of classes there. What is behind is reached in no other way, so the
// converter has to know the shape. The small library here does what Borland's does: it looks for the class, takes the frames
// below apart, and runs the finally and except parts.
#include "report.h"

typedef void(__cdecl *Body)();
extern "C" {
// A class is a pointer to its parent.
const void *thing = nullptr, *child = &thing, *grandchild = &child, *other = nullptr, *by_zero = nullptr, *bad_memory = nullptr;
u32 finals, order, again, raised_again;
int __cdecl try_on(Body);       // which part of its `except on` ran, 0 for none
int __cdecl try_except(Body);   // whether its `except` ran
int __cdecl try_finally(Body);  // its `finally` counts
int __cdecl try_twice(Body, u32 rounds); // two `finally` in each round of a loop, and an `except` around the second
int __cdecl try_again(Body);    // its `except` counts and raises the same thing again

enum : u32 { DELPHI = 0x0eedfade };
// What was raised, as an object: a pointer to its class.
const void **__cdecl object_of(Record *r)
{
    static const void *made;
    if (r->code == DELPHI) return (const void **)r->info[1];
    made = r->code == 0xc0000094u ? &by_zero : r->code == 0xc0000005u ? &bad_memory : &other;
    return &made;
}
// The code for this object in a list of classes, or 0.
u32 __cdecl find_class(const u32 *list, const void **object)
{
    for (u32 i = 0; i < list[0]; ++i) {
        const void *wanted = (const void *)list[1 + i * 2];
        if (!wanted) return list[2 + i * 2];
        for (const void *c = *object; c; c = *(const void *const *)c) if (c == wanted) return list[2 + i * 2];
    }
    return 0;
}
void __cdecl raise_object(const void **object)
{
    const u32 info[7] = {(u32)__builtin_return_address(0), (u32)object};
    RaiseException(DELPHI, 1, 7, info);
}
}

// A handler gets the record, the frame {next, handler, ebp}, the registers. An except part runs on the stack as it was at the
// exception, with the object in eax and [frame, object] on the stack, until done_except or raise_again.
__asm__(R"(
    .intel_syntax noprefix
    .text
handle_on_exception:
    mov eax, [esp + 4]
    test dword ptr [eax + 4], 6
    jne search
    push eax
    call _object_of
    add esp, 4
    mov edx, [esp + 8]
    mov edx, [edx + 4]
    add edx, 5
    push eax
    push edx
    call _find_class
    add esp, 8
    test eax, eax
    je search
    jmp enter
handle_any_exception:
    mov eax, [esp + 4]
    test dword ptr [eax + 4], 6
    jne search
    mov eax, [esp + 8]
    mov eax, [eax + 4]
    add eax, 5
enter:
    push eax                        # where to go
    push dword ptr [esp + 8]
    call _object_of
    add esp, 4
    push eax
    mov edx, [esp + 16]
    push 0
    push dword ptr [esp + 16]
    .byte 0x68                      # push
    .long unwound
    push edx
    call _RtlUnwind@16
unwound:
    pop eax
    pop ecx
    mov edx, [esp + 8]
    mov dword ptr [edx + 4], offset in_except
    mov ebp, [edx + 8]
    push eax
    push edx
    jmp ecx
search:
    mov eax, 1
    ret
in_except:                          # the frame's handler while its except part runs
    mov eax, 1
    ret
handle_finally:
    mov eax, [esp + 4]
    mov edx, [esp + 8]
    test dword ptr [eax + 4], 6
    je search
    mov ecx, [edx + 4]
    mov dword ptr [edx + 4], offset in_except
    push ebx
    push esi
    push edi
    push ebp
    mov ebp, [edx + 8]
    add ecx, 5
    call ecx
    pop ebp
    pop edi
    pop esi
    pop ebx
    mov eax, 1
    ret
done_except:
    pop edx
    mov esp, [esp]
    xor eax, eax
    pop dword ptr fs:[eax]
    pop ecx
    pop ebp
    jmp edx
raise_again:
    mov eax, [esp + 8]
    push eax
    call _raise_object

    .globl _try_on, _try_except, _try_finally, _try_again, _try_twice
_try_on:
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    xor eax, eax
    push ebp
    .byte 0x68                      # push
    .long on_handler
    push dword ptr fs:[eax]
    mov fs:[eax], esp
    call dword ptr [ebp + 8]
    xor eax, eax
    pop edx
    pop ecx
    pop ecx
    mov fs:[eax], edx
    xor eax, eax
    jmp on_done
on_handler:
    {disp32} jmp handle_on_exception
    .long 4
    .long _child, on_child
    .long _by_zero, on_by_zero
    .long _bad_memory, on_bad_memory
    .long 0, on_else
on_child:
    call done_except
    mov eax, 1
    jmp on_done
on_by_zero:
    call done_except
    mov eax, 2
    jmp on_done
on_bad_memory:
    call done_except
    mov eax, 3
    jmp on_done
on_else:
    call done_except
    mov eax, 4
on_done:
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret

_try_except:
    push ebp
    mov ebp, esp
    push ecx
    mov dword ptr [ebp - 4], 7
    xor eax, eax
    push ebp
    .byte 0x68                      # push
    .long any_handler
    push dword ptr fs:[eax]
    mov fs:[eax], esp
    call dword ptr [ebp + 8]
    xor eax, eax
    pop edx
    pop ecx
    pop ecx
    mov fs:[eax], edx
    jmp any_done
any_handler:
    {disp32} jmp handle_any_exception
    mov dword ptr [ebp - 4], 8
    call done_except
any_done:
    mov eax, [ebp - 4]
    sub eax, 7
    pop ecx
    pop ebp
    ret

_try_finally:
    push ebp
    mov ebp, esp
    xor eax, eax
    push ebp
    .byte 0x68                      # push
    .long finally_handler
    push dword ptr fs:[eax]
    mov fs:[eax], esp
    call dword ptr [ebp + 8]
    xor eax, eax
    pop edx
    pop ecx
    pop ecx
    mov fs:[eax], edx
    .byte 0x68                      # push
    .long finally_after
finally_part:
    inc dword ptr [_finals]
    shl dword ptr [_order], 4
    or dword ptr [_order], 1
    ret
finally_handler:
    {disp32} jmp handle_finally
    jmp finally_part
finally_after:
    mov eax, 5
    pop ebp
    ret

_try_twice:
    push ebp
    mov ebp, esp
    push ecx
twice_round:
    xor eax, eax
    push ebp
    .byte 0x68                      # push
    .long one_handler
    push dword ptr fs:[eax]
    mov fs:[eax], esp
    call _worked_once
    xor eax, eax
    pop edx
    pop ecx
    pop ecx
    mov fs:[eax], edx
    .byte 0x68                      # push
    .long one_after
one_part:
    inc dword ptr [_finals]
    ret
one_handler:
    {disp32} jmp handle_finally
    jmp one_part
one_after:
    .byte 0x68                      # push
    .long _worked_once
    call _try_finally
    add esp, 4
    cmp eax, 5
    jne twice_done
    push dword ptr [ebp + 8]
    call _try_except
    add esp, 4
    push dword ptr [ebp + 8]
    call _try_on
    pop ecx
    dec dword ptr [ebp + 12]
    jne twice_round
twice_done:
    mov esp, ebp
    pop ebp
    ret

_try_again:
    push ebp
    mov ebp, esp
    xor eax, eax
    push ebp
    .byte 0x68                      # push
    .long again_handler
    push dword ptr fs:[eax]
    mov fs:[eax], esp
    call dword ptr [ebp + 8]
    xor eax, eax
    pop edx
    pop ecx
    pop ecx
    mov fs:[eax], edx
    jmp again_done
again_handler:
    {disp32} jmp handle_any_exception
    inc dword ptr [_again]
    shl dword ptr [_order], 4
    or dword ptr [_order], 2
    call raise_again
    call done_except
again_done:
    xor eax, eax
    pop ebp
    ret
    .att_syntax
)");

static const void *a_child = &child, *a_grandchild = &grandchild, *a_thing = &thing;
static volatile int zero;
extern "C" u32 worked;
u32 worked;
extern "C" void __cdecl worked_once() { ++worked; }
static void nothing() { ++worked; }
static void raise_child() { raise_object(&a_child); }
static void raise_grandchild() { raise_object(&a_grandchild); }
static void raise_thing() { raise_object(&a_thing); }
static void divide() { zero = 100 / zero; }
static void bad_pointer() { *(volatile int *)16 = 1; }
static void foreign() { RaiseException(0xe0001234u, 0, 0, nullptr); }
static void finally_around_raise() { try_finally(raise_child); }
static void two_finals() { try_finally(finally_around_raise); }
static void finally_around_fault() { try_finally(divide); }
static void again_around_raise() { try_again(finally_around_raise); }
static void except_inside() { try_except(raise_child); ++worked; }

extern "C" void start()
{
    say("nothing raised", try_on(nothing) == 0 && try_except(nothing) == 0 && worked == 2);
    say("on a class", try_on(raise_child) == 1);
    say("on a class by its child", try_on(raise_grandchild) == 1);
    say("a parent is not its child", try_on(raise_thing) == 4);
    say("a division by zero is an object", try_on(divide) == 2);
    say("a bad pointer is an object", try_on(bad_pointer) == 3);
    say("another exception", try_on(foreign) == 4);
    say("except takes any", try_except(raise_child) == 1 && try_except(divide) == 1 && try_except(bad_pointer) == 1);
    say("finally without an exception", try_finally(nothing) == 5 && finals == 1);
    finals = 0;
    say("finally with one", try_on(finally_around_raise) == 1 && finals == 1);
    say("two of them", try_on(two_finals) == 1 && finals == 3);
    say("finally after a fault", try_on(finally_around_fault) == 2 && finals == 4);
    order = 0;
    say("raised again", try_on(again_around_raise) == 1 && again == 1);
    say("first the finally inside, then the except", order == 0x12);
    worked = 0;
    say("an except inside a finally", try_finally(except_inside) == 5 && worked == 1);
    bool good = true;
    for (int i = 0; i < 3000; ++i) good &= try_on(again_around_raise) == 1 && try_on(divide) == 2 && try_except(bad_pointer) == 1;
    say("many times", good);
    finals = worked = 0;
    say("one after the other in a loop", try_twice(raise_child, 20000) == 1 && finals == 40000 && worked == 40000);
    ExitProcess(failures);
}
