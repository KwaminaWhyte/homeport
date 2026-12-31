// The functions of fenv.h in Microsoft's C library, on top of its _controlfp and _statusfp, which each bridge has its own of.
#pragma once
struct FloatSettings { unsigned control, status; };
unsigned crt_float_settings(unsigned value, unsigned mask), crt_float_status(unsigned clear); // what had happened, before those are forgotten
static int own_fegetenv(FloatSettings *out) { return *out = {crt_float_settings(0, 0), crt_float_status(0)}, 0; }
static int own_fesetenv(const FloatSettings *from) { return crt_float_settings(from->control, ~0u), crt_float_status(~0u), 0; }
static int own_feholdexcept(FloatSettings *out) { return own_fegetenv(out), crt_float_status(~0u), 0; }
static int own_fegetround() { return static_cast<int>(crt_float_settings(0, 0) & 0x300); }
static int own_fesetround(unsigned how) { return how & ~0x300u ? 1 : (crt_float_settings(how, 0x300), 0); }
static int own_fetestexcept(unsigned which) { return static_cast<int>(crt_float_status(0) & which); }
static int own_feclearexcept(unsigned which) { return crt_float_status(which & 0x1f), 0; }
