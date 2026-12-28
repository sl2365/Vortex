#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vortex::chorus2
{
// Independent, reference-inspired short-delay chorus. The original chorus
// has its own buffers, clocks and feedback path and is never retuned by this.
using Stereo = std::array<float, 2>;

struct Guide
{
    std::array<float, 8> positions {};
    float low = 0.0f, high = 0.0f;
    int count = 0;
};

class Engine
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(1.0, sampleRate);
        samplesPerMs = static_cast<float>(sr * 0.001);
        alpha = 1.0f - std::exp(-1.0f / static_cast<float>(0.006 * sr));
        for (auto& channel : delay)
            channel.assign(static_cast<size_t>(std::ceil(sr * 0.100)) + 8, 0.0f);
        const float roundedNorm = std::tanh(3.0f);
        for (size_t i = 0; i < sine.size(); ++i)
        {
            sine[i] = static_cast<float>(std::sin(6.283185307179586 * static_cast<double>(i)
                         / static_cast<double>(sine.size() - 1)));
            rounded[i] = std::tanh(3.0f * sine[i]) / roundedNorm;
        }
        reset();
    }

    void reset() noexcept
    {
        // Logical reset; a new write overwrites history before it can be read.
        write = history = 0;
        phases = { 0.07, 0.58, 0.31, 0.83, 0.19, 0.69, 0.43, 0.94 };
        cycles.fill(0);
        mod = {};
        ready = {};
        feedback = {};
    }

    // Remain ready for mode switching while skipping all inactive tap work.
    void observe(Stereo input) noexcept
    {
        if (delay[0].empty()) return;
        for (size_t c = 0; c < 2; ++c)
            delay[c][write] = clean(input[c]);
        increment();
        feedback = {};
    }

    Stereo process(Stereo input, bool mono, float rate, float depthMs,
                   float preDelayMs, float feedbackCoefficient, float width,
                   float shape, const std::array<float, 8>& voiceGains,
                   Guide* guide = nullptr) noexcept
    {
        if (delay[0].empty()) return input;
        // At zero Depth the mode is transparent even at 100% master MIX.
        // Depth controls both short-delay excursion and the chorus contribution.
        const float depth = std::clamp(depthMs / 24.0f, 0.0f, 1.0f);
        // Compress the old useful range into the first ~15 ms, leaving
        // further travel for a more extreme chorus. At 15.00 ms this
        // reproduces the old 23.70 ms amount; at 24 ms it reaches 125%
        // of the former amount. Both endpoints have a finite slope.
        constexpr float bend = 79.0f / 35.0f;
        const float amount = (1.25f * bend * depth)
                            / (1.0f + (bend - 1.0f) * depth);
        // The paired dry / processed reference repeats the same input.
        // At its maximum setting the measured relationship is:
        //   out = 0.5*input + delay(input, 22.5 ms +/- 3 ms at 5 Hz)
        // Left/right use quadrature sine clocks. Intermediate reference
        // settings scale the gain, centre, excursion and speed together.
        // At the shared defaults (Rate .65, Pre 18), DEPTH selects that
        // amount through the progressive response curve above.
        const float strength = amount;
        const float excursion = 3.0f * amount;
        const float centre = 0.8f + 0.65f * preDelayMs + 10.0f * amount;
        // Rate is a separate speed control. Map .65 to the reference
        // maximum sweep speed of 5 Hz; keep both endpoints controllable.
        const float rateAtReferenceAmount = rate <= 0.65f
            ? 0.01f + (rate - 0.01f) * (4.99f / 0.64f)
            : 5.0f + (rate - 0.65f) * (5.0f / 9.35f);
        const float effectiveRate = rateAtReferenceAmount * amount;
        // Keep the first stereo pair dominant, with gentle independent
        // clock offsets for the additional layers.
        constexpr std::array<float, 8> ratios { 1.0f, 0.91f, 1.12f, 0.83f,
                                               1.23f, 0.77f, 1.33f, 0.69f };
        // Extra Depth extends the wet blend and pitch sweep, but must
        // not push the regeneration gain beyond its former safe ceiling.
        const float loop = 0.82f * feedbackCoefficient * std::min(strength, 1.0f);
        for (size_t c = 0; c < 2; ++c)
            delay[c][write] = clean(input[c] + loop * feedback[c]);
        Stereo primary {}, layers {};
        float layerEnergy = 0.0f;
        // The existing Chorus 1 smoother includes N^-0.65 normalisation.
        // Undo that common factor for mode 2 only: voice 1 never loses
        // level when more voices are selected, including during transitions.
        const float referenceGain = std::max(0.000001f, voiceGains[0]);
        if (guide != nullptr) *guide = {};
        for (size_t v = 0; v < phases.size(); ++v)
        {
            const float gain = v == 0 ? 1.0f
                : std::clamp(voiceGains[v] / referenceGain, 0.0f, 1.0f);
            if (gain > 0.0000001f)
            {
                if (v != 0) layerEnergy += gain * gain;
                const float offset = 1.3f * static_cast<float>(v);
                float totalMs = 0.0f;
                const int channels = mono ? 1 : 2;
                for (int c = 0; c < channels; ++c)
                {
                    const auto k = static_cast<size_t>(c);
                    // Quadrature stereo motion gives the main pair a
                    // smooth, distinct chorus sweep rather than static width.
                    const double unwrapped = phases[v] + (c == 0 ? 0.0 : 0.25);
                    const auto cycle = cycles[v] + static_cast<std::uint64_t>(unwrapped >= 1.0);
                    const float p = static_cast<float>(unwrapped - std::floor(unwrapped));
                    const int a = std::clamp(static_cast<int>(shape), 0, 7);
                    const int b = std::min(7, a + 1);
                    const float wa = wave(a, p, cycle, v);
                    const float target = wa + (wave(b, p, cycle, v) - wa)
                        * std::clamp(shape - static_cast<float>(a), 0.0f, 1.0f);
                    auto& state = mod[k][v];
                    if (!ready[k][v]) { state = target; ready[k][v] = true; }
                    else
                    {
                        // Limit the velocity of the fractional read head
                        // during waveform resets, never dividing by zero.
                        const float maxStep = 0.65f / std::max(1.0f, excursion * samplesPerMs);
                        // Sine is inherently smooth and follows the measured curve
                        // without a low-pass phase or amplitude error. Retain
                        // smoothing for discontinuous shapes and slew all moves.
                        const float response = shape <= 0.0f ? 1.0f : alpha;
                        state += std::clamp(response * (target - state), -maxStep, maxStep);
                    }
                    const float ms = centre + offset + excursion * state;
                    const float delayed = tap(k, ms * samplesPerMs);
                    if (v == 0) primary[k] = delayed;
                    else layers[k] += gain * delayed;
                    totalMs += ms;
                }
                if (guide != nullptr)
                {
                    guide->positions[v] = totalMs / static_cast<float>(channels);
                    guide->count = static_cast<int>(v + 1);
                    guide->low = centre - excursion;
                    guide->high = centre + offset + excursion;
                }
            }
            // All clocks advance while active, with no re-phasing on voice changes.
            phases[v] += static_cast<double>(effectiveRate * ratios[v]) / sr;
            if (phases[v] >= 1.0)
            {
                const auto wraps = std::floor(phases[v]);
                phases[v] -= wraps;
                cycles[v] += static_cast<std::uint64_t>(wraps);
            }
        }
        if (mono)
        {
            primary[1] = primary[0];
            layers[1] = layers[0];
        }
        // Independent feedback from the main voice means that changing
        // VOICES cannot weaken its sweep or feed its extra taps back into it.
        for (size_t c = 0; c < 2; ++c)
            feedback[c] = std::tanh(primary[c]);
        increment();
        if (amount <= 0.0f) return input;
        // The main moving copy now approaches the level of the input,
        // instead of sitting far below it. The extra voices form a quieter
        // independent layer and cannot attenuate the primary pair.
        const float layerGain = 0.20f / std::sqrt(1.0f + layerEnergy);
        Stereo wet { primary[0] + layerGain * layers[0],
                     primary[1] + layerGain * layers[1] };
        if (!mono)
        {
            const float mid = 0.5f * (wet[0] + wet[1]);
            wet[0] = mid + width * (wet[0] - mid);
            wet[1] = mid + width * (wet[1] - mid);
        }
        // A true direct-to-chorused blend: at full Depth the moving
        // signal is dominant, not a faint layer under an almost dry input.
        const float directGain = 1.0f - 0.5f * strength;
        return { directGain * input[0] + strength * wet[0],
                 directGain * input[1] + strength * wet[1] };
    }

private:
    static float clean(float x) noexcept
    { return std::isfinite(x) ? std::clamp(x, -16.0f, 16.0f) : 0.0f; }

    void increment() noexcept
    {
        history = std::min(history + 1, delay[0].size());
        if (++write == delay[0].size()) write = 0;
    }

    float tap(size_t channel, float samples) const noexcept
    {
        const auto& line = delay[channel];
        const float d = std::clamp(samples, 1.0f, static_cast<float>(line.size() - 3));
        const auto whole = static_cast<size_t>(d);
        const float frac = d - static_cast<float>(whole);
        // Until the ring has warmed after reset, unread initial samples are zero.
        const auto past = [&](size_t offset)
        {
            if (offset > history) return 0.0f;
            return line[write >= offset ? write - offset : write + line.size() - offset];
        };
        // Linear fractional-delay interpolation matches the observed
        // reference signal. Read bounds, history and slew handling stay safe.
        const float a = past(whole), b = past(whole + 1);
        return a + frac * (b - a);
    }

    static float tableAt(const std::array<float, 4097>& table, float p) noexcept
    {
        const float x = p * static_cast<float>(table.size() - 1);
        const auto i = std::min(table.size() - 2, static_cast<size_t>(x));
        return table[i] + (x - static_cast<float>(i)) * (table[i + 1] - table[i]);
    }

    static float randomAt(std::uint64_t cycle, size_t voice) noexcept
    {
        std::uint64_t n = cycle + 0x9e3779b97f4a7c15ULL * (voice + 1);
        n = (n ^ (n >> 30)) * 0xbf58476d1ce4e5b9ULL;
        n = (n ^ (n >> 27)) * 0x94d049bb133111ebULL;
        n ^= n >> 31;
        return static_cast<float>(n >> 40) * (2.0f / 16777215.0f) - 1.0f;
    }

    float wave(int shape, float p, std::uint64_t cycle, size_t voice) const noexcept
    {
        switch (shape)
        {
            case 0: return tableAt(sine, p);
            case 1: return 1.0f - 4.0f * std::abs(p - 0.5f);
            case 2: return 2.0f * p - 1.0f;
            case 3: return 1.0f - 2.0f * p;
            case 4: return 2.0f * p * p * p - 1.0f;
            case 5: { const float q = 1.0f - p; return 1.0f - 2.0f * q * q * q; }
            case 6: { const float a = randomAt(cycle, voice), b = randomAt(cycle + 1, voice);
                      return a + (b - a) * (p * p * (3.0f - 2.0f * p)); }
            case 7: return tableAt(rounded, p);
            default: return 0.0f;
        }
    }

    double sr = 44100.0;
    float samplesPerMs = 44.1f, alpha = 1.0f;
    std::array<std::vector<float>, 2> delay;
    std::array<float, 4097> sine {}, rounded {};
    std::array<double, 8> phases {};
    std::array<std::uint64_t, 8> cycles {};
    std::array<std::array<float, 8>, 2> mod {};
    std::array<std::array<bool, 8>, 2> ready {};
    Stereo feedback {};
    size_t write = 0, history = 0;
};
}
