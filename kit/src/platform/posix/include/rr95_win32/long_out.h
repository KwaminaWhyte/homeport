#ifndef RR95_WIN32_LONG_OUT_H
#define RR95_WIN32_LONG_OUT_H

/* On Windows DWORD is unsigned long, so C++ source gives an unsigned long's address to calls that fill
 * a DWORD. Here unsigned long has 64 bits: these overloads fill a DWORD and widen it afterwards. They
 * are templates so that NULL still picks the plain function. */
#ifdef __cplusplus
#include <type_traits>

template <class U> class Rr95DwordOut {
    U *to;
    DWORD value;
public:
    explicit Rr95DwordOut(U *target) : to(target), value(target ? (DWORD)*target : 0) {}
    ~Rr95DwordOut() { if (to) *to = (U)value; }
    operator LPDWORD() { return to ? &value : nullptr; }
};
template <class U> inline Rr95DwordOut<U> rr95_dword_out(U *target) { return Rr95DwordOut<U>(target); }
#define RR95_LONG_OUT(U) template <class U, typename std::enable_if<sizeof(U) == 8 && std::is_integral<U>::value, int>::type = 0>

RR95_LONG_OUT(U) inline BOOL ReadFile(HANDLE file, LPVOID buffer, DWORD bytes, U *read, LPOVERLAPPED overlapped)
{
    return ReadFile(file, buffer, bytes, rr95_dword_out(read), overlapped);
}
RR95_LONG_OUT(U) inline BOOL WriteFile(HANDLE file, LPCVOID buffer, DWORD bytes, U *written, LPOVERLAPPED overlapped)
{
    return WriteFile(file, buffer, bytes, rr95_dword_out(written), overlapped);
}
#endif

#endif
