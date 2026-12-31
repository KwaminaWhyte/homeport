// The digits that managed code gets for a float or double: what Windows' _ecvt_s gives.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

extern "C" void guest_managed_digits64(char *, int32_t, double, int32_t, int32_t *, int32_t *);
static int failures;
static void is(double value, int count, const char *wanted, int wanted_point, bool wanted_minus = false)
{
    char digits[349];
    int32_t point = 77, minus = 77;
    guest_managed_digits64(digits, sizeof digits, value, count, &point, &minus);
    const bool good = !std::strcmp(digits, wanted) && point == wanted_point && !!minus == wanted_minus;
    std::printf("%s %.17g with %d digits: %s, %d\n", good ? "ok     " : "FAILED ", value, count, digits, point);
    failures += !good;
}
int main()
{
    is(1.2345f, 7, "1234500", 1), is(12.345, 15, "123450000000000", 2), is(-0.001, 15, "100000000000000", -2, true);
    is(0, 7, "0000000", 0), is(-0., 3, "000", 0, true), is(123456789, 7, "1234568", 9), is(.1, 17, "10000000000000001", 0);
    is(999.9996f, 6, "100000", 4), is(9.5, 1, "1", 2);                                                          // one place more
    is(2.5, 1, "3", 1), is(.125, 2, "13", 0), is(2097152.5, 7, "2097153", 7), is(2.4999999999999996, 1, "2", 1); // five rounds up
    is(1.7976931348623157e308, 17, "17976931348623157", 309), is(5e-324, 15, "494065645841247", -323);
    is(1, 50, "10000000000000000000000000000000000000000000000000", 1);
    is(std::numeric_limits<double>::infinity(), 7, "", 0), is(1, 0, "", 0), is(1, 349, "", 0);                   // no room for the end
    return failures != 0;
}
