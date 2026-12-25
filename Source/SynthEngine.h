#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <cstdint>

namespace og
{
/** tanh racional (acotada, sin llamadas transcendentes, nunca produce NaN). */
inline float fastTanh (float x) noexcept
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

//==============================================================================
/** Parámetros leídos una vez por bloque (hilo de audio). */
struct Params
{
    // Input & tracking
    float inputGainDb = 0.0f, compressor = 0.4f, trackingSens = 0.65f;
    int   source = 0;                 // 0 Guitar, 1 Hex, 2 Line
    bool  fastTracking = true, polyMode = false;
    // VCO & duet
    int   vcoMode = 0;                // 0 Single, 1 Duet, 2 Octave, 3 Fuzz Blend
    float pitchShiftSt = 0.0f, glideMs = 15.0f, detuneCents = 0.0f;
    int   waveform = 0;               // 0 Saw, 1 Trapezoid
    // VCF
    float cutoffHz = 1800.0f, resonance = 0.25f, envMod = 0.5f;
    int   envMode = 0;                // 0 Normal, 1 Off, 2 Invert
    float attackMs = 25.0f, keyTrack = 0.5f;
    // LFO
    float lfoRateHz = 4.5f, lfoDepth = 0.0f;
    int   lfoWave = 0;                // 0 Triangle, 1 Sine
    int   lfoTarget = 0;              // 0 VCO, 1 VCF, 2 Both
    // Mix & FX
    float synthLevel = 0.85f, hexFuzz = 0.0f;
    int   chorusMode = 0;             // 0 Off, 1 I, 2 II
    float chorusRateHz = 0.8f;
    bool  directDryBlend = false;
    float masterDb = 0.0f;
    bool  outputLimiter = true, bypass = false;
    bool  phaseLock = true;           // VCO sincronizado en fase con la fundamental de la guitarra
};

struct Meters
{
    float inPeak = 0.0f, outPeak = 0.0f, f0 = 0.0f;
    bool  clip = false, signal = false;
};

//==============================================================================
/** Motor de síntesis: guitarra mono -> (tracking) -> VCO/VCF/FX -> estéreo.
    Sin asignaciones de memoria en process(); todo se reserva en prepare(). */
class SynthEngine
{
public:
    /** Reserva memoria. maxSampleRate = frecuencia máxima a la que se llamará a process(). */
    void prepare (double maxSampleRate);

    /** L = entrada mono (se sobrescribe con la salida izquierda), R = salida derecha.
        sr = frecuencia real de este bloque (puede ser x4 si hay oversampling). */
    void process (float* L, float* R, int numSamples, double sr, const Params& p, Meters& m);

private:
    //---------------------------------------------------------------- DSP blocks
    struct SVF   // filtro de estado TPT (paso bajo)
    {
        float s1 = 0, s2 = 0, a1 = 1, a2 = 0, a3 = 0;
        void set (float fc, float q, float sr)
        {
            const float g = std::tan (3.14159265f * juce::jlimit (10.0f, 0.45f * sr, fc) / sr);
            const float k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        float lp (float v0) noexcept
        {
            const float v3 = v0 - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return v2;
        }
        void reset() { s1 = s2 = 0; }
    };

    struct Ladder   // escalera 4 polos estilo IR3109 (OTA), tanh por etapa
    {
        float s[4] = { 0, 0, 0, 0 }, y4 = 0;
        float process (float x, float G, float k) noexcept
        {
            float in = fastTanh (x - k * y4);
            for (int i = 0; i < 4; ++i)
            {
                const float v = (fastTanh (in) - s[i]) * G;
                const float y = v + s[i];
                s[i] = y + v;
                in = y;
            }
            y4 = in;
            return in;
        }
        void reset() { for (auto& v : s) v = 0; y4 = 0; }
    };

    struct OnePole { float z = 0; float lp (float x, float a) noexcept { z += a * (x - z); return z; } };

    void setupRate (double sr);

    //---------------------------------------------------------------- state
    double maxRate = 192000.0, cachedRate = 0.0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         inGainSm, resSm, levelSm, fuzzSm, masterSm, bypassSm;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutSm;
    bool snapSmoothers = true;

    // input / compressor / sidechain / tracker
    OnePole tilt, scHp, fuzzLp, fuzzDc, synthDc, subLp, chL1, chL2, chR1, chR2;
    float cEnv = 0, env = 0, slowEnv = 0, apk = 0, prevXs = 0;
    SVF   scSvf;
    bool  armed = false, haveCross = false, pitchValid = false, gate = false;
    double counter = 0, lastTc = 0, lastCrossCounter = 0;
    int   pending = 0; float pendF = 0, f0 = 110.0f, lgTarget = 6.78f, lg = 6.78f;
    int   sinceTrig = 0, scTick = 0, holdCnt = 0, ctrlCount = 0;
    float scFc = 900.0f;
    bool  aligned = false; int alignTimer = 0;
    // valores de control (se recalculan a ~22 kHz, no por muestra)
    float cG = 0.1f, cK = 0.0f, cInG = 1.0f, cDt1 = 0.002f, cDt2 = 0.002f, cDrive = 2.0f, cLfo = 0.0f;

    // osciladores / envolventes
    float ph1 = 0, ph2 = 0, envF = 0, vg = 0; bool subFlip = false;
    float lfoPhase = 0;
    Ladder ladder;
    uint32_t rng = 0x12345678u;

    // chorus / limiter
    std::vector<float> chorusBuf;
    size_t wr = 0; float chPhase = 0;
    float limG = 1.0f;

    // coeficientes dependientes de la frecuencia de muestreo
    float cAtt = 0, cRel = 0, envAtt = 0, slowAtt = 0, slowRel = 0, apkDecay = 0,
          fuzzA = 0, dcA = 0, subA = 0, relF = 0, gA = 0, gR = 0, limRel = 0, bbdA = 0;
};
} // namespace og
