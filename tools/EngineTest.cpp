// Tests offline del motor: tracking de pitch, ausencia de silencios/cortes, cancelación de fase, robustez (NaN) y CPU.
#include "SynthEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <complex>

static float rms (const float* x, int n) { double s = 0; for (int i = 0; i < n; ++i) s += (double) x[i] * x[i]; return (float) std::sqrt (s / std::max (1, n)); }
static std::complex<double> goertzel (const float* x, int n, double f, double sr)
{
    std::complex<double> a = 0; for (int i = 0; i < n; ++i) a += (double) x[i] * std::polar (1.0, -6.283185307 * f * i / sr); return a * (2.0 / n);
}
static void pluck (std::vector<float>& L, double sr, float f, float amp, float tau)
{
    for (size_t i = 0; i < L.size(); ++i)
    {
        const float t = (float) (i / sr), dec = std::exp (-t / tau);
        float s = 0; for (int h = 1; h <= 8; ++h) s += (h == 2 ? 0.9f : 1.0f / (float) h) * std::sin (6.2831853f * f * (float) h * t);
        L[i] = amp * dec * s * 0.5f;
    }
}
static void run (og::SynthEngine& e, std::vector<float>& L, std::vector<float>& R, double sr, const og::Params& p, og::Meters& m)
{
    for (size_t off = 0; off < L.size(); off += 256)
        e.process (L.data() + off, R.data() + off, (int) std::min<size_t> (256, L.size() - off), sr, p, m);
}

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  [%s] %s\n", ok ? "OK" : "FALLO", what); fails += ! ok; };

    for (bool os : { false, true })
    {
        const double sr = os ? 44100.0 * 4.0 : 44100.0;
        std::printf ("== %s (%.0f Hz)\n", os ? "4x oversampling" : "1x", sr);

        // ---- 1. Tracking
        {
            og::SynthEngine eng; eng.prepare (44100.0 * 4.0);
            og::Params p; p.vcoMode = 1; p.pitchShiftSt = 7; p.lfoDepth = 0.3f; p.chorusMode = 2; p.hexFuzz = 0.4f; p.resonance = 0.9f;
            bool ok = true; float maxOut = 0; bool nan = false;
            for (float f : { 110.0f, 196.0f, 329.63f, 82.41f, 246.94f })
            {
                std::vector<float> L ((size_t) (sr * 0.6)), R (L.size()); pluck (L, sr, f, 0.7f, 0.8f);
                og::Meters m; float f0 = 0;
                for (size_t off = 0; off < L.size(); off += 512)
                { eng.process (L.data() + off, R.data() + off, (int) std::min<size_t> (512, L.size() - off), sr, p, m); if (off > L.size() / 2) f0 = m.f0; }
                ok &= std::abs (f0 / f - 1.0f) < 0.02f;
                for (size_t i = 0; i < L.size(); ++i) { nan |= ! std::isfinite (L[i] + R[i]); maxOut = std::max (maxOut, std::max (std::abs (L[i]), std::abs (R[i]))); }
            }
            check (ok, "tracking de 5 notas (82-330 Hz) dentro del 2 %");
            check (! nan && maxOut <= 0.95f, "sin NaN y salida <= techo del limitador");
        }

        // ---- 2. Sin silencios mientras la guitarra suena (nota larga que decae 10 s, varios patches)
        struct Patch { const char* name; float cutoff, res, envMod, attack, key; int envMode; };
        for (auto pt : { Patch { "default", 1800, 0.25f, 0.5f, 25, 0.5f, 0 }, Patch { "filtro cerrado + ataque lento", 300, 0.65f, 1.0f, 1400, 0.3f, 0 },
                         Patch { "envolvente invertida", 500, 0.45f, 0.85f, 120, 0.3f, 2 } })
        {
            og::SynthEngine eng; eng.prepare (44100.0 * 4.0);
            og::Params p; p.cutoffHz = pt.cutoff; p.resonance = pt.res; p.envMod = pt.envMod; p.attackMs = pt.attack; p.keyTrack = pt.key; p.envMode = pt.envMode;
            std::vector<float> L ((size_t) (sr * 10.0)), R (L.size()); pluck (L, sr, 196.0f, 0.7f, 2.2f);
            std::vector<float> in (L);
            og::Meters m; run (eng, L, R, sr, p, m);
            const int win = (int) (sr * 0.02); int longestMs = 0, cur = 0;
            for (size_t off = (size_t) (sr * 0.2); off + win < L.size(); off += (size_t) win)
            {
                const bool inputAudible = rms (in.data() + off, win) > 0.0015f;       // > -56 dB
                const bool outSilent = std::max (rms (L.data() + off, win), rms (R.data() + off, win)) < 1.0e-4f;
                cur = (inputAudible && outSilent) ? cur + 20 : 0; longestMs = std::max (longestMs, cur);
            }
            char msg[160]; std::snprintf (msg, sizeof msg, "sin silencios (%s): tramo mudo más largo = %d ms", pt.name, longestMs);
            check (longestMs == 0, msg);
        }

        // ---- 3. Sin cancelación de fase entre guitarra seca y sinte (Direct Dry Blend, unísono)
        for (bool lock : { true, false })
        {
            og::SynthEngine eng; eng.prepare (44100.0 * 4.0);
            og::Params p; p.directDryBlend = true; p.cutoffHz = 12000; p.resonance = 0; p.envMode = 1; p.keyTrack = 0; p.compressor = 0; p.phaseLock = lock; p.outputLimiter = false;
            std::vector<float> L ((size_t) (sr * 3.0)), R (L.size());
            for (size_t i = 0; i < L.size(); ++i) L[i] = 0.25f * std::sin (6.2831853 * 196.0 * (double) i / sr + 0.3);
            og::Meters m; run (eng, L, R, sr, p, m);
            const int win = (int) (sr * 0.1); double mn = 1e9, mx = 0;
            for (size_t off = (size_t) (sr * 0.6); off + win < L.size(); off += (size_t) win)
            { const double a = std::abs (goertzel (L.data() + off, win, 196.0, sr)); mn = std::min (mn, a); mx = std::max (mx, a); }
            std::printf ("  fundamental con phaseLock=%d: min %.3f  max %.3f  (guitarra seca sola = %.3f)\n", (int) lock, mn, mx, 0.25 * 0.7);
            if (lock) check (mn > 0.25 * 0.7 * 0.95 && mx / mn < 1.3, "la fundamental no se cancela ni bate (sincronía de fase)");
        }

        // ---- 4. Robustez: parámetros extremos + ráfagas de ruido
        {
            og::SynthEngine eng; eng.prepare (44100.0 * 4.0);
            og::Params p; p.inputGainDb = 24; p.resonance = 1.0f; p.cutoffHz = 12000; p.envMod = 1; p.hexFuzz = 1; p.vcoMode = 2; p.chorusMode = 2; p.lfoDepth = 1; p.lfoRateHz = 20; p.lfoTarget = 2; p.polyMode = true;
            std::vector<float> L ((size_t) (sr * 4.0)), R (L.size()); unsigned s = 1;
            for (size_t i = 0; i < L.size(); ++i) { s = s * 1664525u + 1013904223u; const float nz = ((s >> 8) / 8388608.0f - 1.0f); L[i] = ((i / (size_t) (sr * 0.5)) % 2 ? 1.0f : 0.02f) * nz; }
            og::Meters m; run (eng, L, R, sr, p, m); bool fin = true; float mx = 0;
            for (size_t i = 0; i < L.size(); ++i) { fin &= std::isfinite (L[i] + R[i]); mx = std::max (mx, std::max (std::abs (L[i]), std::abs (R[i]))); }
            check (fin && mx <= 0.95f, "parámetros extremos + ruido: todo finito y limitado");
            // tras el abuso, una nota normal debe seguir sonando
            std::vector<float> N ((size_t) (sr * 0.8)), NR (N.size()); pluck (N, sr, 196.0f, 0.7f, 0.8f);
            p = og::Params(); run (eng, N, NR, sr, p, m);
            check (rms (N.data() + N.size() / 2, (int) (sr * 0.2)) > 0.003f, "el motor se recupera y sigue sonando tras el abuso");
        }

        // ---- 5. CPU
        {
            og::SynthEngine eng; eng.prepare (44100.0 * 4.0);
            og::Params p; p.vcoMode = 1; p.chorusMode = 2; p.hexFuzz = 0.5f; p.lfoDepth = 0.3f; p.compressor = 0.6f;
            std::vector<float> L ((size_t) (sr * 5.0)), R (L.size()); pluck (L, sr, 196.0f, 0.7f, 1.5f); og::Meters m;
            const auto t0 = std::chrono::steady_clock::now(); run (eng, L, R, sr, p, m);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("  CPU del motor: %.1f %% de un núcleo (tiempo real)\n", 100.0 * secs / 5.0);
            check (secs / 5.0 < 0.25, "CPU del motor < 25 % de un núcleo");
        }
    }
    std::printf (fails ? "RESULTADO: %d FALLOS\n" : "RESULTADO: TODO OK\n", fails);
    return fails ? 1 : 0;
}
