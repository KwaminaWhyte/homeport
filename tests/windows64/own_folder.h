// A folder for the files of this run alone. Every run starts in the program's own folder, and tests run side by side.
#pragma once
#include "report.h"

API u32 GetCurrentProcessId();
API int CreateDirectoryA(const char *, void *);
API int RemoveDirectoryA(const char *);
API int SetCurrentDirectoryA(const char *);

struct OwnFolder {
    char name[13] = "run_";
    OwnFolder()
    {
        for (int i = 0; i < 8; ++i) name[4 + i] = "0123456789abcdef"[GetCurrentProcessId() >> 4 * i & 15];
        name[12] = 0;
        CreateDirectoryA(name, nullptr);
        SetCurrentDirectoryA(name);
    }
    ~OwnFolder()
    {
        SetCurrentDirectoryA("..");
        say("nothing is left in the folder of this run", RemoveDirectoryA(name));
    }
};
