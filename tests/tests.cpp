#include <cfenv>
#include <cmath>
#include <limits>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "mbdsp/Compressor.hpp"
#include "mbdsp/Controls/Controls.hpp"
#include "mbdsp/DelayLine.hpp"
#include "mbdsp/EnvelopeFollower.hpp"
#include "mbdsp/Oversampler.hpp"
#include "mbdsp/TapTempo.hpp"
#include "mbdsp/Utils.hpp"
#include "mbdsp/daisy/Serialization.hpp"

using namespace mbdsp;
using namespace Catch::Matchers;

TEST_CASE("fast_pow2", "[utils]")
{
    for(float f = 0; f < 10; f += .1) { REQUIRE_THAT(fastpow2(f), WithinRel(std::pow(2, f), .01)); }
}

TEST_CASE("fast_pow10", "[utils]")
{
    for(float f = 0; f < 10; f += .1)
    {
        REQUIRE_THAT(fast_pow10(f), WithinRel(std::pow(10, f), .01));
    }
}

TEST_CASE("log2_approx", "[utils]")
{
    for(float f = .1f; f < 10; f += .1)
    {
        REQUIRE_THAT(log2_approx(f), WithinAbs(std::log2f(f), .01f));
    }
}

TEST_CASE("powf_approx", "[utils]")
{
    for(float f = .01f; f < 10; f += .01)
    {
        for(int n = 1; n <= 3; n += 1)
        {
            REQUIRE_THAT(powf_approx(f, n), WithinRel(std::pow(f, 1 << (n - 1)), .25));
        }
    }
}

TEST_CASE("db_to_amp", "[utils]")
{
    for(float db = -48; db < 48; db += .5)
    {
        REQUIRE_THAT(db_to_amp(db), WithinRel(std::pow(10.f, db / 20.f), .01f));
    }
}

TEST_CASE("amp_to_db", "[utils]")
{
    // we lose accuracy near zero
    for(float amp = .015; amp < 10; amp += .1)
    {
        REQUIRE_THAT(amp_to_db(amp), WithinRel(std::log10(amp) * 20.f, .05f));
    }
}

TEST_CASE("EnvFollower uses the sample rate from Init", "[envelope]")
{
    EnvFollower<float> env;
    env.Init(EnvFollower<float>::PEAK, 10, 100, 5, 48000);
    // a 10 ms attack at 48 kHz moves only a little in one sample
    REQUIRE(env.Process(1.f) < .01f);
    REQUIRE_THAT(env.GetHold(), WithinRel(5.f, .001f));
}

TEST_CASE("TapTempo returns correct beat length", "[taptempo]")
{
    TapTempo<int> tap;
    tap.Init(10);
    REQUIRE(tap.Tap(1) == 0);
    for(auto i : {3, 5, 7, 9, 11}) { REQUIRE(tap.Tap(i) == 2); }
    REQUIRE(tap.GetBeatLength() == 2);
}

TEST_CASE("TapTempo rejects taps over max length", "[taptempo]")
{
    TapTempo<int> tap;
    tap.Init(10);
    REQUIRE(tap.Tap(2) == 0);
    REQUIRE(tap.Tap(3) == 1);

    // over max length, should reset
    REQUIRE(tap.Tap(15) == 0);
    REQUIRE(tap.GetBeatLength() == 0);
    REQUIRE(tap.Tap(16) == 1);
}

TEST_CASE("Oversampler calls processor correct number of times", "[oversampler]")
{
    Oversampler<float> os;
    os.Init();
    size_t n_calls = 0;
    const auto processor = [&n_calls](float in) {
        n_calls++;
        return in;
    };
    const auto out = os.Process(0, processor);
    REQUIRE(n_calls == 2);
}

TEST_CASE("Delay line returns sample at correct delay", "[delayline]")
{
    const std::vector<float> in_buff = {0, 1, 2, 3, 4, 5};
    DelayLine<float> dl;
    dl.Init(in_buff.size());

    for(auto x : in_buff) { dl.Write(x); }

    REQUIRE(dl.Read(1) == 5);
    REQUIRE(dl.Read(2) == 4);
    REQUIRE(dl.Read(4) == 2);

    for(size_t i = 0; i < 100; ++i)
    {
        dl.Write(i);
        REQUIRE(dl.Read(1) == i);
    }
}

TEST_CASE("Delay line interpolates between samples", "[delayline]")
{
    const std::vector<float> in_buff = {0, 1, 2, 3, 4, 5};
    DelayLine<float> dl;
    dl.Init(in_buff.size());
    dl.Write(1);
    dl.Write(2);
    const auto read = dl.Read(1.5);
    REQUIRE(read > 1);
    REQUIRE(read < 2);
}

TEST_CASE("RemapExp", "[controls]")
{
    auto val = 0.f;
    auto input = [&val]() {
        return val;
    };

    auto ctrl = Control<float>{}.Init(input).Remap<Remap::Exponential<float, 0.f, 100.f, 2.f>>();
    for(val = 0; val < 1; val += .1f) { REQUIRE_THAT(ctrl(), WithinRel(val * val * 100, .01f)); }
}

TEST_CASE("Control dirty signal ignores small changes", "[controls]")
{
    auto val = .5f;
    int dirty = 0;
    auto ctrl = Control<float>{}.Init([&val] { return val; }).SetDirtySignal([&dirty] { ++dirty; });

    REQUIRE(ctrl() == .5f);
    REQUIRE(dirty == 1);

    // ADC-sized jitter: the value follows, the signal does not fire
    for(auto jitter : {.5004f, .4997f, .5002f})
    {
        val = jitter;
        REQUIRE(ctrl() == jitter);
    }
    REQUIRE(dirty == 1);

    val = .51f;
    REQUIRE(ctrl() == .51f);
    REQUIRE(dirty == 2);
}

struct TestKnob
{
    float v;
    float Value() const { return v; }
};

TEST_CASE("Control Offset, Add, Clamp and Logarithmic chain", "[controls]")
{
    TestKnob knob{0}, cv{0};
    Control<float> ctrl;
    ctrl.Init(&knob).Offset(-.1f).Add(&cv).Clamp(0, 1).Remap<Remap::Logarithmic<float, 1.5f, 12.f>>();

    // knob - .1 + cv = .5: geometric middle of [1.5, 12]
    knob.v = .4f;
    cv.v = .2f;
    REQUIRE_THAT(ctrl(), WithinRel(std::sqrt(1.5f * 12.f), 1e-4f));

    // .25 of the way in log scale
    cv.v = -.05f;
    REQUIRE_THAT(ctrl(), WithinRel(1.5f * std::pow(8.f, .25f), 1e-4f));

    // clamped to 1
    knob.v = .9f;
    cv.v = .5f;
    REQUIRE_THAT(ctrl(), WithinRel(12.f, 1e-4f));
}

TEST_CASE("PitchControl", "[controls]")
{
    float v_oct;
    auto v_oct_fn = [&v_oct]() {
        return v_oct;
    };
    auto coarse = []() {
        return 0.f;
    };

    constexpr float f_base = 440.f;
    constexpr float v_max = 10.f;

    auto ctrl = PitchControl<float>::Build<f_base, f_base, v_max>(v_oct_fn, coarse);

    // a4
    v_oct = 0 / v_max;
    REQUIRE(ctrl() == 440);

    // a5
    v_oct = 1 / v_max;
    REQUIRE(ctrl() == 880);

    // a6
    v_oct = 2 / v_max;
    REQUIRE(ctrl() == 1760);

    // a7
    v_oct = 3 / v_max;
    REQUIRE(ctrl() == 3520);
}

TEST_CASE("PitchControlFine", "[controls]")
{
    float v_oct;
    auto v_oct_fn = [&v_oct] {
        return v_oct;
    };
    auto coarse = [] {
        return 0.f;
    };

    float fine;
    auto fine_fn = [&fine] {
        return fine;
    };

    constexpr float f_base = 440.f;
    constexpr float v_max = 10.f;
    constexpr float fine_semis = 12.f;

    auto ctrl = PitchControl<float>::Build<f_base, f_base, fine_semis, v_max>(v_oct_fn, coarse, fine_fn);

    // Bb4x
    v_oct = 0 / v_max;
    fine = 1 / fine_semis;
    REQUIRE_THAT(ctrl(), WithinRel(466.1638f, .01f));

    // c6
    v_oct = 1 / v_max;
    fine = 3 / fine_semis;
    REQUIRE_THAT(ctrl(), WithinRel(1046.502f, .01f));

    // a7
    v_oct = 2 / v_max;
    fine = 12 / fine_semis;
    REQUIRE_THAT(ctrl(), WithinRel(3520.f, .01f));
}

struct TestParams
{
    float a;
    std::uint8_t b;  // followed by padding
    float c;
};

TEST_CASE("Serialization round trip through flash", "[serialization]")
{
    const TestParams in{1.5f, 7, -2.f};
    const auto saved = mbdaisy::Serialize(3, in);

    // FlashSave writes only size() bytes; the rest of the erased flash reads 0xFF
    mbdaisy::FlashData<TestParams> flash;
    std::memset(&flash, 0xFF, sizeof(flash));
    std::memcpy(&flash, &saved, saved.size());

    const auto out = mbdaisy::Deserialize<TestParams>(3, flash);
    REQUIRE(out);
    REQUIRE(out->a == in.a);
    REQUIRE(out->b == in.b);
    REQUIRE(out->c == in.c);

    REQUIRE_FALSE(mbdaisy::Deserialize<TestParams>(4, flash));

    auto bad = flash;
    bad.body[0] ^= 1;
    REQUIRE_FALSE(mbdaisy::Deserialize<TestParams>(3, bad));

    bad = flash;
    bad.body_size = 0xFFFFFFFF;
    REQUIRE_FALSE(mbdaisy::Deserialize<TestParams>(3, bad));
}

// Feeds a constant level to a new compressor until the envelope settles.
// Returns the gain reduction in dB.
static float SettledGainReductionDb(float level_db)
{
    Compressor<float> comp;
    comp.Init(EnvFollower<float>::PEAK, .01f, 100, 0, 4, 6, 48000, false);
    comp.SetThreshold(-20);
    const auto amp = std::pow(10.f, level_db / 20.f);
    for(int i = 0; i < 2000; ++i) { comp.Process(amp); }
    return comp.GetGainReductionDb();
}

TEST_CASE("Compressor static curve", "[compressor]")
{
    // threshold -20 dB, ratio 4, knee 6 dB (-23 dB to -17 dB)
    constexpr float slope = 1 - 1 / 4.f;

    REQUIRE(SettledGainReductionDb(-30) == 0);

    // inside the knee: -slope * (env - lower)^2 / (2 * knee)
    REQUIRE_THAT(SettledGainReductionDb(-20), WithinAbs(-slope * 9 / 12, 1e-3));

    // above the knee: slope * (threshold - env)
    REQUIRE_THAT(SettledGainReductionDb(-10), WithinAbs(slope * -10, 1e-3));

    // continuous at the upper knee edge
    const auto inside = SettledGainReductionDb(-17.001f);
    const auto outside = SettledGainReductionDb(-16.999f);
    REQUIRE_THAT(inside, WithinAbs(-slope * 3, 1e-2));
    REQUIRE_THAT(inside, WithinAbs(outside, 1e-2));
}

TEST_CASE("Compressor passes silence", "[compressor]")
{
    Compressor<float> comp;
    comp.Init(EnvFollower<float>::PEAK, .01f, 100, 0, 4, 6, 48000, false);
    comp.SetThreshold(-20);

    // log10(0) raises FE_DIVBYZERO and gives -inf, which -ffast-math builds do not allow
    std::feclearexcept(FE_ALL_EXCEPT);
    for(int i = 0; i < 100; ++i) { REQUIRE(comp.Process(0) == 0); }
    REQUIRE_FALSE(std::fetestexcept(FE_DIVBYZERO));
    REQUIRE(comp.Env() == 0);
    REQUIRE(comp.GetGainReductionDb() == 0);
}
