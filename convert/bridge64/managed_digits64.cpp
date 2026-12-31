// The digits of a number, for managed code. The class library that comes with a Windows game gets those of every float and double from
// its runtime, which has the call from Windows' C library. On a Mac Mono's own answer is nothing at all, and every number read 0.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// As _ecvt_s: `count` digits without a point, where the point belongs, and whether there is a minus. A five rounds up.
extern "C" void guest_managed_digits64(char *digits, int32_t size, double value, int32_t count, int32_t *point, int32_t *minus)
{
    enum { MOST = 40, MORE = 45 }; // a double that is not a tie shows it within as many more
    *point = 0, *minus = std::signbit(value);
    if (!digits || size < 1) return;
    *digits = 0;
    if (count < 1 || count >= size || !std::isfinite(value)) return;
    std::memset(digits, '0', static_cast<size_t>(count));
    digits[count] = 0;
    if (value == 0) return;
    const int wanted = count > MOST ? MOST : count;
    char text[MOST + MORE + 16];
    std::snprintf(text, sizeof text, "%.*e", wanted + MORE, std::fabs(value));
    text[1] = text[0]; // where the point was
    std::memcpy(digits, text + 1, static_cast<size_t>(wanted));
    *point = std::atoi(std::strchr(text, 'e') + 1) + 1;
    if (text[1 + wanted] < '5') return;
    int i = wanted - 1;
    for (; i >= 0 && digits[i] == '9'; --i) digits[i] = '0';
    if (i >= 0) ++digits[i];
    else digits[0] = '1', ++*point;
}
