#include "internal.h"

/* Rounds to nearest, halves away from zero; -1 means the answer does not fit or the divisor is zero. */
int WINAPI MulDiv(int number, int numerator, int denominator)
{
    if (!denominator) return -1;
    int64_t product = (int64_t)number * numerator, half = llabs((int64_t)denominator) / 2;
    bool negative = (product < 0) != (denominator < 0);
    int64_t result = (llabs(product) + half) / llabs((int64_t)denominator);
    if (result > INT32_MAX) return -1;
    return (int)(negative ? -result : result);
}
