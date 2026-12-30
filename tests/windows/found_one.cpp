// The DLLs of found.cpp, which differ in their answer. The other found_ files say theirs and include this one.
#ifndef ANSWER
#define ANSWER 41
#endif
extern "C" int __stdcall DllMain(void *, unsigned, void *) { return 1; }
extern "C" int __stdcall found_answer(int value) { return value < 0 ? *reinterpret_cast<volatile int *>(16) : value - 2 + ANSWER; }
