#ifndef DSPUTILS_HPP
#define DSPUTILS_HPP

#include <algorithm>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <fenv.h>
#include <optional>
#include <gcem.hpp>
#include "Concepts.hpp"

namespace mbdsp
{

constexpr auto MS_PER_SEC = 1000;
constexpr auto SEC_PER_MIN = 60;

class PreventDenormals
{
public:
    PreventDenormals() : _env_prev(fenv_t{})
    {
        if(fegetenv(&*_env_prev) == 0)
        {
#ifdef FE_DFL_DISABLE_SSE_DENORMS_ENV
            fesetenv(FE_DFL_DISABLE_SSE_DENORMS_ENV);
#elif defined(FE_DFL_DISABLE_DENORMS_ENV)
            fesetenv(FE_DFL_DISABLE_DENORMS_ENV);
#endif
        }
        else { _env_prev.reset(); }
    }
    ~PreventDenormals()
    {
        if(_env_prev) fesetenv(&*_env_prev);
    }

private:
    std::optional<fenv_t> _env_prev;
};

template <typename T>
constexpr T samples_to_ms(T samples, T sample_rate)
{
    return samples * static_cast<T>(MS_PER_SEC) / sample_rate;
}

template <typename T>
constexpr T ms_to_samples(T ms, T sample_rate)
{
    return ms * sample_rate * .001;
}

template <typename T>
constexpr T samples_to_sec(T samples, T sample_rate)
{
    return samples / sample_rate;
}

template <concepts::numeric V>
constexpr V semitone_coeff(V semitones)
{
    return gcem::pow<V>(2, semitones / 12);
}

template <concepts::numeric V>
constexpr V shift_semitones(V freq, V semitones)
{
    return freq * semitone_coeff(semitones);
}

/**
 * From https://openaudio.blogspot.com/2017/02/faster-log10-and-pow.html
 */
template <class Float_t>
constexpr Float_t fast_pow10(Float_t x)
{
    return std::exp(static_cast<Float_t>(2.302585092994046) * x);
}

/**
 * From https://openaudio.blogspot.com/2017/02/faster-log10-and-pow.html
 */
template <class Float_t>
constexpr Float_t log2_approx(Float_t x)
{
    Float_t Y, F;
    int E;
    F = std::frexp(gcem::abs<Float_t>(x), &E);
    Y = 1.23149591368684f;
    Y *= F;
    Y += -4.11852516267426f;
    Y *= F;
    Y += 6.02197014179219f;
    Y *= F;
    Y += -3.13396450166353f;
    Y += E;
    return Y;
}

/**
 * From https://openaudio.blogspot.com/2017/02/faster-log10-and-pow.html
 */
template <class Float_t>
constexpr Float_t log10_approx(Float_t x)
{
    return log2_approx(x) * static_cast<Float_t>(0.3010299956639812);
}

template <class Float_t>
constexpr Float_t amp_to_db(Float_t amp)
{
    return log10(amp) * static_cast<Float_t>(20);
}

template <class Float_t>
constexpr Float_t db_to_amp(Float_t db)
{
    return fast_pow10(db / static_cast<Float_t>(20));
}

/**
 * Fast (but rough) power approximation. Returns about f^(2^(n-1)), for n >= 1.
 * The error is about 11% for n = 2 and increases with n.
 *
 * Originally Stefan Stenzel, from
 * https://www.musicdsp.org/en/latest/Other/133-fast-power-and-root-estimates-for-32bit-floats.html
 */
inline float powf_approx(float f, int n)
{
    auto l = std::bit_cast<std::int32_t>(f);
    l -= 0x3F800000;
    l <<= (n - 1);
    l += 0x3F800000;
    return std::bit_cast<float>(l);
}

/**
 * Fast root approximation.
 *
 * Originally Stefan Stenzel, from
 * https://www.musicdsp.org/en/latest/Other/133-fast-power-and-root-estimates-for-32bit-floats.html
 */
inline float root_approx(float f, int n)
{
    auto* lp = reinterpret_cast<long*>(&f);
    auto l = *lp;
    l -= 0x3F800000l;
    l >>= (n - 1);
    l += 0x3F800000l;
    *lp = l;
    return f;
}

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp3(float x) { return (6 + x * (6 + x * (3 + x))) * 0.16666666f; }

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp4(float x)
{
    return (24 + x * (24 + x * (12 + x * (4 + x)))) * 0.041666666f;
}

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp5(float x)
{
    return (120 + x * (120 + x * (60 + x * (20 + x * (5 + x))))) * 0.0083333333f;
}

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp6(float x)
{
    return 720 + x * (720 + x * (360 + x * (120 + x * (30 + x * (6 + x))))) * 0.0013888888f;
}

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp7(float x)
{
    return (5040 + x * (5040 + x * (2520 + x * (840 + x * (210 + x * (42 + x * (7 + x))))))) *
           0.00019841269f;
}

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp8(float x)
{
    return (40320 +
            x * (40320 +
                 x * (20160 + x * (6720 + x * (1680 + x * (336 + x * (56 + x * (8 + x)))))))) *
           2.4801587301e-5;
}

/**
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp9(float x)
{
    return (362880 +
            x * (362880 +
                 x * (181440 +
                      x * (60480 +
                           x * (15120 + x * (3024 + x * (504 + x * (72 + x * (9 + x))))))))) *
           2.75573192e-6;
}

/**
 * Exp approximation for values in the range [0, 7.5]. Max error ~0.45%
 *
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastexp(float x)
{
    if(x < 2.5)
        return 2.7182818f * fastexp5(x - 1.f);
    else if(x < 5)
        return 33.115452f * fastexp5(x - 3.5f);
    else
        return 403.42879f * fastexp5(x - 6.f);
}

/**
 * pow2 approxmiation for values in the range [0, 10.58].l Max error ~0.45%
 *
 * By uh.etle.fni@yfoocs from
 * https://www.musicdsp.org/en/latest/Other/222-fast-exp-approximations.html
 */
inline constexpr float fastpow2(float x) { return fastexp(x * 0.6931472f); }

template <class Numeric_t>
inline constexpr Numeric_t clamp(Numeric_t in, Numeric_t min, Numeric_t max)
{
    return std::min(std::max(in, min), max);
}

/**
 * @brief Remaps an input value in the range [0, 1] to range [min, max]
 */
template <class Numeric_t>
inline constexpr Numeric_t remap(Numeric_t in, Numeric_t min, Numeric_t max)
{
    return min + in * (max - min);
}

/**
 * @brief Remaps an input value in the range [0, 1] to range [min, max]
 */
template <class Numeric_t>
inline constexpr Numeric_t remap_exp(Numeric_t in, Numeric_t min, Numeric_t max)
{
    return remap(in * in, min, max);
}

/**
 * @brief Remaps an input value in the range [old_min, old_max] to range
 * [new_min, new_max]
 */
template <class Numeric_t>
inline constexpr Numeric_t remap(Numeric_t in, Numeric_t old_min, Numeric_t old_max,
                                 Numeric_t new_min, Numeric_t new_max)
{
    return (in - old_min) / (old_max - old_min) * (new_max - new_min) + new_min;
}

/**
 * @brief Remaps an input value in the range [old_min, old_max] to range
 * [new_min, new_max]
 */
template <class Numeric_t>
inline constexpr Numeric_t remap_exp(Numeric_t in, Numeric_t old_min, Numeric_t old_max,
                                     Numeric_t new_min, Numeric_t new_max)
{
    return remap(in * in, new_min, new_max, old_min, old_max);
}

// https://stackoverflow.com/questions/1903954/is-there-a-standard-sign-function-signum-sgn-in-c-c#4609795
template <class Numeric_t>
inline constexpr int sign(Numeric_t val)
{
    return (static_cast<Numeric_t>(0) < val) - (val < static_cast<Numeric_t>(0));
}

template <class Numeric_t>
inline constexpr Numeric_t ms_to_bpm(Numeric_t ms)
{
    return ms / static_cast<Numeric_t>(MS_PER_SEC * SEC_PER_MIN);
}

template <class Numeric_t>
inline constexpr bool within_tolerance(Numeric_t target, Numeric_t val,
                                       Numeric_t tolerance_percent = 5)
{
    const auto tolerance = target * tolerance_percent * .01;
    return val >= target - tolerance && val <= target + tolerance;
}

}  // namespace mbdsp

#endif  // DSPUTILS_HPP