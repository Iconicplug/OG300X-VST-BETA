#include "SynthEngine.h"
#include <algorithm>

namespace og
{
namespace
{
constexpr float kPi = 3.14159265358979f;

inline float dbToLin (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

/** Coeficiente de un polo para una constante de tiempo en ms. */
inline float tconst (float ms, double sr) noexcept
{
    return 1.0f - std::exp (-1.0f / (std::max (0.01f, ms) * 0.001f * (float) sr));
}

inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)         { t /= dt;           return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt)  { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

/** Distorsión asimétrica: semi-suave arriba (tanh), dura abajo. */
inline float asymClip (float x) noexcept { return x >= 0.0f ? fastTanh (x) : std::max (x, -0.6f); }

inline float tri (float ph) noexcept { ph -= std::floor (ph); return 4.0f * std::abs (ph - 0.5f) - 1.0f; }

inline bool within (float a, float b, float tol) noexcept { return std::abs (a / b - 1.0f) < tol; }
} // namespace

//==============================================================================
void SynthEngine::prepare (double maxSampleRate)
{
    maxRate = maxSampleRate;
    chorusBuf.assign ((size_t) (0.05 * maxSampleRate) + 64, 0.0f);
    cachedRate = 0.0;
}

void SynthEngine::setupRate (double sr)
{
    cachedRate = sr;
    const float fs = (float) sr;

    // estados a cero (cambio de frecuencia de muestreo / oversampling)
    tilt = scHp = fuzzLp = fuzzDc = synthDc = subLp = chL1 = chL2 = chR1 = chR2 = {};
    scSvf.reset(); ladder.reset();
    std::fill (chorusBuf.begin(), chorusBuf.end(), 0.0f);
    holdCnt = 0; ctrlCount = 0; scFc = 900.0f; aligned = false; alignTimer = 0;
    cEnv = env = slowEnv = apk = prevXs = 0; armed = haveCross = pitchValid = gate = false;
    counter = lastTc = lastCrossCounter = 0; pending = 0; envF = vg = 0; limG = 1.0f; wr = 0;
    scSvf.set (900.0f, 1.0f, fs);

    for (auto* s : { &inGainSm, &resSm, &levelSm, &fuzzSm, &masterSm, &bypassSm }) s->reset (sr, 0.02);
    cutSm.reset (sr, 0.02);
    snapSmoothers = true;

    cAtt = tconst (3.0f, sr);   cRel = tconst (150.0f, sr);
    envAtt = tconst (1.0f, sr); slowAtt = tconst (30.0f, sr); slowRel = tconst (400.0f, sr);
    apkDecay = std::exp (-1.0f / (0.03f * fs));
    fuzzA = 1.0f - std::exp (-2.0f * kPi * 3200.0f / fs);
    dcA   = 1.0f - std::exp (-2.0f * kPi * 15.0f / fs);
    subA  = 1.0f - std::exp (-2.0f * kPi * 1500.0f / fs);
    bbdA  = 1.0f - std::exp (-2.0f * kPi * 6500.0f / fs);
    relF  = tconst (300.0f, sr);
    gA = tconst (2.0f, sr); gR = tconst (60.0f, sr);
    limRel = tconst (60.0f, sr);
}

//==============================================================================
void SynthEngine::process (float* L, float* R, int n, double sr, const Params& p, Meters& m)
{
    if (std::abs (sr - cachedRate) > 0.5) setupRate (sr);
    const float fs = (float) sr;

    //------------------------------------------------------------ constantes por bloque
    const float srcGain  = p.source == 1 ? 1.8f : (p.source == 2 ? 0.7f : 1.0f);
    const float scMul    = p.source == 1 ? 2.2f : 1.7f;
    const float hystMul  = p.source == 1 ? 0.8f : (p.source == 2 ? 1.2f : 1.0f);
    const bool  tiltOn   = (p.source == 0);
    const float tiltA    = 1.0f - std::exp (-2.0f * kPi * 9000.0f / fs);

    const float sens     = juce::jlimit (0.0f, 1.0f, p.trackingSens);
    const float openThr  = dbToLin (-70.0f + 25.0f * (1.0f - sens));
    const float closeThr = openThr * 0.35f;                       // histéresis de -9 dB
    const int   holdSamples = (int) (0.15f * fs);                   // la puerta no se cierra hasta 150 ms después
    const float hFrac    = (0.45f - 0.35f * sens) * hystMul;
    const float floorH   = std::max (openThr * 0.7f, 0.0012f);

    constexpr float compThr = 0.05f;
    const float ratio    = 1.0f + p.compressor * 7.0f;
    const float compExp  = 1.0f / ratio - 1.0f;
    const float makeup   = 1.0f + p.compressor * 1.5f;

    const float envRel   = tconst ((p.fastTracking ? 70.0f : 160.0f) * (p.polyMode ? 1.5f : 1.0f), sr);
    const float pitchSmooth = p.fastTracking ? 0.85f : 0.4f;
    const int   needConfirm = p.polyMode ? 1 : (p.fastTracking ? 2 : 3);
    const float scHpA    = 1.0f - std::exp (-2.0f * kPi * 40.0f / fs);

    const float riseA    = tconst (p.glideMs, sr);
    const float fallA    = tconst (p.glideMs * 1.5f, sr);
    const float attA     = tconst (p.attackMs, sr);

    const float detRatio1 = std::exp2 ( 0.5f * p.detuneCents / 1200.0f);
    const float ratio2    = std::exp2 ((p.pitchShiftSt * 100.0f - 0.5f * p.detuneCents) / 1200.0f);
    const bool  duet = p.vcoMode == 1, oct = p.vcoMode == 2, fuzzBlend = p.vcoMode == 3;
    const float d1 = duet ? detRatio1 : 1.0f;

    const int   alignMax = (int) (0.025f * fs);
    const int   ctrlN    = std::max (1, (int) std::lround (fs / 22050.0f));   // frecuencia de control ~22 kHz
    const float lfoInc   = p.lfoRateHz / fs;
    const bool  lfoVco   = p.lfoTarget != 1, lfoVcf = p.lfoTarget != 0;
    const float chRate   = p.chorusMode == 2 ? p.chorusRateHz * 1.6f : p.chorusRateHz;
    const float chBase   = p.chorusMode == 2 ? 5.5f : 3.5f;
    const float chDepth  = p.chorusMode == 2 ? 2.6f : 1.6f;
    const float chInc    = chRate / fs;
    const size_t bufN    = chorusBuf.size();
    const float  maxDelay = (float) bufN - 4.0f;
    const float  ceilLim = 0.944f;

    if (snapSmoothers)
    {
        inGainSm.setCurrentAndTargetValue (dbToLin (p.inputGainDb));
        cutSm.setCurrentAndTargetValue (juce::jlimit (20.0f, 12000.0f, p.cutoffHz));
        resSm.setCurrentAndTargetValue (p.resonance);
        levelSm.setCurrentAndTargetValue (p.synthLevel);
        fuzzSm.setCurrentAndTargetValue (p.hexFuzz);
        masterSm.setCurrentAndTargetValue (dbToLin (p.masterDb));
        bypassSm.setCurrentAndTargetValue (p.bypass ? 1.0f : 0.0f);
        snapSmoothers = false;
    }
    inGainSm.setTargetValue (dbToLin (p.inputGainDb));
    cutSm.setTargetValue (juce::jlimit (20.0f, 12000.0f, p.cutoffHz));
    resSm.setTargetValue (p.resonance);
    levelSm.setTargetValue (p.synthLevel);
    fuzzSm.setTargetValue (p.hexFuzz);
    masterSm.setTargetValue (dbToLin (p.masterDb));
    bypassSm.setTargetValue (p.bypass ? 1.0f : 0.0f);

    float peakIn = 0.0f, peakOut = 0.0f;

    //------------------------------------------------------------ bucle por muestra
    for (int i = 0; i < n; ++i)
    {
        float raw = L[i];
        if (! std::isfinite (raw)) raw = 0.0f;

        // ---- 1. Input gain + curva de la fuente
        float x = raw * inGainSm.getNextValue() * srcGain;
        if (tiltOn) x = tilt.lp (x, tiltA);
        peakIn = std::max (peakIn, std::abs (x));

        // ---- 2. Compresor feed-forward suave
        const float ax = std::abs (x);
        cEnv += (ax > cEnv ? cAtt : cRel) * (ax - cEnv);
        float xc = x;
        if (p.compressor > 0.001f && cEnv > compThr)
            xc *= std::pow (cEnv / compThr, compExp);
        xc *= makeup;

        // ---- 3. Envolvente de amplitud + puerta
        const float axc = std::abs (xc);
        env     += (axc > env ? envAtt : envRel) * (axc - env);
        slowEnv += (axc > slowEnv ? slowAtt : slowRel) * (axc - slowEnv);
        ++sinceTrig;

        bool retrigger = false;
        if (! gate && env > openThr)                          { gate = true; retrigger = true; holdCnt = holdSamples; aligned = false; alignTimer = 0; }
        else if (gate)
        {
            if (env >= closeThr)                              holdCnt = holdSamples;
            else if (--holdCnt <= 0)                          { gate = false; haveCross = false; }
            if (gate && sinceTrig > (int) (0.06f * fs)
                && env > slowEnv * 2.0f && env > openThr * 2.0f) retrigger = true;   // nueva pulsación
        }
        if (retrigger) { envF = 0.0f; sinceTrig = 0; }

        // ---- 4. Filtro sidechain de fundamental
        if ((scTick++ & 63) == 0)
            { scFc = pitchValid ? juce::jlimit (150.0f, 1800.0f, f0 * scMul) : 900.0f; scSvf.set (scFc, 1.0f, fs); }
        const float xh = xc - scHp.lp (xc, scHpA);
        const float xs = scSvf.lp (xh);

        // ---- 5. Tracking: Schmitt trigger + cruce por cero con interpolación
        apk = std::max (std::abs (xs), apk * apkDecay);
        const float h = std::max (apk * hFrac, floorH);
        if (xs < -h) armed = true;
        if (armed && prevXs < 0.0f && xs >= 0.0f && apk > floorH * 2.0f)
        {
            armed = false;
            const float frac01 = -prevXs / (xs - prevXs);
            const double tc = counter - 1.0 + (double) frac01;
            if (haveCross)
            {
                const double period = tc - lastTc;
                if (period >= fs / 1500.0 && period <= fs / 55.0)
                {
                    lastTc = tc; lastCrossCounter = counter;
                    const float f = (float) (fs / period);
                    auto accept = [&] (float nf) { f0 = nf; lgTarget = std::log2 (nf); pitchValid = true; pending = 0; };

                    if (! pitchValid)
                    {
                        if (pending > 0 && within (f, pendF, 0.04f)) { pendF = f; if (++pending >= 2) accept (f); }
                        else { pending = 1; pendF = f; }
                    }
                    else if (within (f, f0, 0.03f))
                    {
                        f0 += (f - f0) * pitchSmooth; lgTarget = std::log2 (f0); pending = 0;
                    }
                    else
                    {
                        if (pending > 0 && within (f, pendF, 0.04f)) ++pending; else { pending = 1; pendF = f; }
                        if (pending >= needConfirm) accept (f);   // guarda anti-salto de octava
                    }
                }
                else if (period > fs / 55.0) { lastTc = tc; lastCrossCounter = counter; }

                // Sincronía de fase VCO <-> fundamental (como el integrador sincronizado del GR-300):
                // evita que el sinte y la guitarra seca batan o se cancelen entre sí.
                if (p.phaseLock && pitchValid && std::abs (lgTarget - lg) < 0.004f
                    && ! (lfoVco && p.lfoDepth > 0.01f) && ! (duet && std::abs (p.detuneCents) > 1.0f))
                {
                    const float r = f0 / scFc;
                    float lag = std::atan2 (r, 1.0f - r * r) - std::atan (40.0f / f0);       // retardo del sidechain (rad)
                    if (tiltOn) lag += std::atan (f0 / 9000.0f);
                    float want = 0.5f + lag / (2.0f * kPi) - frac01 * cDt1;
                    want -= std::floor (want);
                    float e = want - ph1; e -= std::round (e);
                    if (! aligned) { ph1 = want; aligned = true; }                          // alineación dura al inicio de la nota (VCA aún cerrado)
                    else           ph1 += juce::jlimit (-0.02f, 0.02f, 0.3f * e);           // luego, corrección suave (sin saltos audibles)
                    ph1 -= std::floor (ph1);
                }
            }
            else { lastTc = tc; lastCrossCounter = counter; haveCross = true; }
        }
        prevXs = xs;
        counter += 1.0;
        if (pitchValid && counter - lastCrossCounter > 0.08 * fs) { pitchValid = false; haveCross = false; }

        // ---- 6. Glide (rise/fall) en dominio logarítmico (por muestra, solo aritmética)
        lg += (lgTarget - lg) * (lgTarget > lg ? riseA : fallA);

        // ---- 7. Bloque de control (~22 kHz): LFO, frecuencias, envolvente de filtro, coeficientes del VCF
        if (--ctrlCount <= 0)
        {
            ctrlCount = ctrlN;
            cLfo = (p.lfoWave == 1 ? std::sin (2.0f * kPi * lfoPhase) : tri (lfoPhase)) * p.lfoDepth;
            lfoPhase += lfoInc * (float) ctrlN; lfoPhase -= std::floor (lfoPhase);

            const float fBase = std::exp2 (lg + (lfoVco ? cLfo / 12.0f : 0.0f));
            const float f1 = fBase * d1;
            cDt1 = juce::jlimit (1.0e-5f, 0.45f, f1 / fs);
            cDt2 = juce::jlimit (1.0e-5f, 0.45f, fBase * ratio2 / fs);
            cDrive = 1.25f + 1.95f * juce::jlimit (0.0f, 1.0f, (500.0f - f1) / 430.0f);

            const float envLevel = envF * juce::jlimit (0.0f, 1.0f, env * 6.0f);
            float octEnv = 0.0f;
            if (p.envMode == 0)      octEnv = p.envMod * 5.0f * envLevel;
            else if (p.envMode == 2) octEnv = p.envMod * 5.0f * (1.0f - envLevel);

            const float keyOct = p.keyTrack * (lg - 8.0301f);            // log2(261.63) = 8.0301
            float fc = cutSm.skip (ctrlN) * std::exp2 (octEnv + keyOct + (lfoVcf ? cLfo * 2.0f : 0.0f));
            fc = std::max (fc, 1.25f * fBase);                            // guarda de fundamental: el filtro nunca apaga la nota
            fc = juce::jlimit (20.0f, std::min (18000.0f, 0.4f * fs), fc);
            const float g = std::tan (kPi * fc / fs);
            cG = g / (1.0f + g);
            cK = resSm.skip (ctrlN) * 4.2f;
            cInG = 1.0f + 0.45f * cK;
        }

        // ---- 8. VCOs
        const float dt1 = cDt1, dt2 = cDt2, drive = cDrive;

        auto osc = [&] (float ph, float dt)
        {
            float s = 2.0f * ph - 1.0f - polyBlep (ph, dt);
            if (p.waveform == 1) s = juce::jlimit (-1.0f, 1.0f, s * drive) * 0.8f;   // trapezoide: cresta achatada
            return s;
        };

        ph1 += dt1; bool wrapped = false;
        if (ph1 >= 1.0f) { ph1 -= 1.0f; wrapped = true; }
        const float o1 = osc (ph1, dt1);
        float v = o1;

        if (duet)
        {
            ph2 += dt2; if (ph2 >= 1.0f) ph2 -= 1.0f;
            v = 0.6f * (o1 + osc (ph2, dt2));
        }
        else if (oct)
        {
            if (wrapped) subFlip = ! subFlip;                       // flip-flop /2
            const float sub = subLp.lp (subFlip ? 1.0f : -1.0f, subA);
            v = 0.65f * o1 + 0.6f * sub;
        }
        else if (fuzzBlend)
            v = 0.55f * o1 + 0.45f * asymClip (o1 * 6.0f);

        // ---- 9. VCA (ley compresiva: sustain estable, sin caídas bruscas de nivel)
        if (gate && ! aligned) ++alignTimer;
        const bool lockActive = p.phaseLock && ! (lfoVco && p.lfoDepth > 0.01f) && ! (duet && std::abs (p.detuneCents) > 1.0f);
        const bool vcaOpen = gate && (aligned || ! lockActive || alignTimer > alignMax);   // espera <= 25 ms a que el VCO esté en fase
        vg += ((vcaOpen ? 1.0f : 0.0f) - vg) * (vcaOpen ? gA : gR);
        const float ampLaw = 1.3f * env / (env + 0.03f);
        v *= ampLaw * vg;

        // ---- 10. Envolvente de filtro
        envF += ((gate ? 1.0f : 0.0f) - envF) * (gate ? attA : relF);

        // ---- 11. VCF escalera -24 dB (coeficientes del bloque de control)
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float nz = (float) (int32_t) rng * 2.3283064e-10f * 1.0e-5f;     // semilla de auto-oscilación
        float lad = ladder.process ((v + nz) * cInG, cG, cK);
        if (! (std::abs (lad) < 20.0f)) { ladder.reset(); lad = 0.0f; }          // protección ante inestabilidad

        // ---- 12. Hex Fuzz paralelo
        const float fzAmt = fuzzSm.getNextValue();
        float par = 0.0f;
        if (fzAmt > 0.001f)
        {
            const float fz = fuzzLp.lp (asymClip (v * (3.0f + 22.0f * fzAmt)), fuzzA);
            par = (fz - fuzzDc.lp (fz, dcA)) * fzAmt * 0.55f;
        }

        // ---- 13. Mezcla synth + dry
        float mix = (lad * 0.8f + par) * levelSm.getNextValue() * 1.3f;
        mix -= synthDc.lp (mix, dcA);
        if (p.directDryBlend) mix += x * 0.7f;

        // ---- 14. Chorus BBD estéreo
        float outL = mix, outR = mix;
        if (p.chorusMode != 0)
        {
            chorusBuf[wr] = mix;
            auto read = [&] (float delayMs)
            {
                const float d = juce::jlimit (1.0f, maxDelay, delayMs * 0.001f * fs);
                float pos = (float) wr - d; if (pos < 0.0f) pos += (float) bufN;
                const size_t i0 = (size_t) pos, i1 = (i0 + 1) % bufN; const float fr = pos - (float) i0;
                return chorusBuf[i0] + fr * (chorusBuf[i1] - chorusBuf[i0]);
            };
            const float wl = chL2.lp (chL1.lp (read (chBase + chDepth * tri (chPhase)), bbdA), bbdA);
            const float wrr = chR2.lp (chR1.lp (read (chBase + chDepth * tri (chPhase + 0.5f)), bbdA), bbdA);
            outL = mix + 0.7f * wl;
            outR = mix + 0.7f * wrr;
            wr = (wr + 1) % bufN;
            chPhase += chInc; if (chPhase >= 1.0f) chPhase -= 1.0f;
        }

        // ---- 15. Master + limitador brickwall (ataque instantáneo)
        const float mg = masterSm.getNextValue();
        outL *= mg; outR *= mg;
        if (p.outputLimiter)
        {
            const float pk = std::max (std::abs (outL), std::abs (outR));
            const float target = pk > ceilLim ? ceilLim / pk : 1.0f;
            limG = std::min (target, limG + (1.0f - limG) * limRel);
            if (! std::isfinite (limG)) limG = 1.0f;
            outL *= limG; outR *= limG;
        }

        if (! std::isfinite (outL + outR)) { outL = outR = 0.0f; limG = 1.0f; ladder.reset(); }   // nunca dejes el audio mudo por un NaN

        // ---- 16. Bypass con crossfade
        const float bm = bypassSm.getNextValue();
        outL = outL * (1.0f - bm) + raw * bm;
        outR = outR * (1.0f - bm) + raw * bm;

        peakOut = std::max (peakOut, std::max (std::abs (outL), std::abs (outR)));
        L[i] = outL; R[i] = outR;
    }

    m.inPeak = peakIn; m.outPeak = peakOut;
    m.clip = peakIn > 0.99f; m.signal = gate;
    m.f0 = pitchValid ? f0 : 0.0f;
}
} // namespace og
