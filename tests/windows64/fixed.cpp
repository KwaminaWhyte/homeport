// A program that cannot move: tests/python/test_starts_over.py puts something where it must be.
#include "report.h"
extern "C" void start() { say("it runs where it must", GetModuleHandleA(nullptr) == (HANDLE)0x140000000); ExitProcess(failures); }
