#pragma once
//==============================================================================
//  Circuit model of the classic DS-1 style distortion pedal.
//
//  Signal chain (all voltages, run at the oversampled rate):
//
//   in ─► input HPF ─► transistor booster (gain + soft rail clip) ─► coupling HPF
//      ─► op-amp gain stage  H(s) = 1 + Zf/Zg   (Dist pot sets Rf)
//          Zf = Rdist || Cf (100 pF)      Zg = 4.7 kΩ + 0.47 µF
//      ─► op-amp rail saturation
//      ─► 2.2 kΩ / 10 nF RC into anti-parallel 1N4148 diodes to ground
//          (solved as an ODE: implicit trapezoidal + Newton–Raphson)
//      ─► passive tone stack: LPF 234 Hz  ↔  HPF 1063 Hz blend (mid scoop)
//      ─► level pot ─► output DC block
//
//  Plain C++ (no JUCE dependency) so it can be unit-tested offline.
//==============================================================================

#include <algorithm>
#include <cmath>

namespace ds1
{
constexpr double kPi = 3.14159265358979323846;

//------------------------------------------------------------------------------
struct OnePole
{
    double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;

    void setHighPass (double fc, double fs)
    {
        const double K = std::tan (kPi * fc / fs), n = 1.0 / (1.0 + K);
        b0 = n; b1 = -n; a1 = (K - 1.0) * n;
    }
    void setLowPass (double fc, double fs)
    {
        const double K = std::tan (kPi * fc / fs), n = 1.0 / (1.0 + K);
        b0 = K * n; b1 = K * n; a1 = (K - 1.0) * n;
    }
    inline double process (double x)
    {
        const double y = b0 * x + b1 * x1 - a1 * y1;
        x1 = x; y1 = y;
        return y;
    }
    void reset() { x1 = y1 = 0; }
};

//------------------------------------------------------------------------------
// Second-order section designed from an analog prototype via bilinear transform.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0; // transposed direct form II

    // H(s) = (B0 + B1 s + B2 s^2) / (A0 + A1 s + A2 s^2)
    void setAnalog (double B0, double B1, double B2,
                    double A0, double A1, double A2, double fs)
    {
        const double c = 2.0 * fs, c2 = c * c;
        const double a0 = A0 + A1 * c + A2 * c2;
        b0 = (B0 + B1 * c + B2 * c2) / a0;
        b1 = (2.0 * B0 - 2.0 * B2 * c2) / a0;
        b2 = (B0 - B1 * c + B2 * c2) / a0;
        a1 = (2.0 * A0 - 2.0 * A2 * c2) / a0;
        a2 = (A0 - A1 * c + A2 * c2) / a0;
    }
    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

//------------------------------------------------------------------------------
// Asymmetric soft rail limiter (transistor / op-amp running on a 9 V supply).
inline double railClip (double x, double posRail, double negRail)
{
    return x >= 0.0 ? posRail * std::tanh (x / posRail)
                    : negRail * std::tanh (x / negRail);
}

//------------------------------------------------------------------------------
// RC low-pass feeding a pair of anti-parallel silicon diodes to ground:
//   C dV/dt = (Vin - V)/R - 2 Is sinh(V / (n Vt))
class DiodeClipper
{
public:
    void prepare (double sampleRate)
    {
        T = 1.0 / sampleRate;
        reset();
    }
    void reset() { v = 0; fPrev = 0; }

    inline double process (double vin)
    {
        constexpr double R = 2.2e3, C = 0.01e-6;
        constexpr double Is = 2.52e-9, nVt = 1.752 * 25.85e-3;
        constexpr double invRC = 1.0 / (R * C), k = 2.0 * Is / C, invNVt = 1.0 / nVt;

        const double hT = 0.5 * T;
        const double vPrev = v;
        double x = v; // initial guess: last state

        for (int it = 0; it < 16; ++it)
        {
            const double arg = std::clamp (x * invNVt, -60.0, 60.0);
            const double sh = std::sinh (arg), ch = std::cosh (arg);
            const double f = (vin - x) * invRC - k * sh;
            const double g = x - vPrev - hT * (f + fPrev);
            const double dg = 1.0 + hT * (invRC + k * ch * invNVt);
            double step = g / dg;
            step = std::clamp (step, -0.25, 0.25); // damped Newton for stability
            x -= step;
            if (std::abs (step) < 1e-10)
                break;
        }

        v = x;
        const double arg = std::clamp (v * invNVt, -60.0, 60.0);
        fPrev = (vin - v) * invRC - k * std::sinh (arg);
        return v;
    }

private:
    double T = 1.0 / 384000.0;
    double v = 0, fPrev = 0;
};

//------------------------------------------------------------------------------
class DS1Model
{
public:
    // Input voltage that corresponds to digital full scale (1.0).
    static constexpr double kInputVoltsPerFS = 1.0;

    void prepare (double oversampledRate)
    {
        fs = oversampledRate;

        inputHP.setHighPass (33.0, fs);     // input coupling into booster
        boosterLP.setLowPass (12000.0, fs); // booster Miller/HF roll-off
        couplingHP.setHighPass (15.0, fs);  // booster → op-amp coupling cap
        clipper.prepare (fs);
        toneLP.setLowPass (234.0, fs);
        toneHP.setHighPass (1063.0, fs);
        outputDC.setHighPass (10.0, fs);

        distCurrent = distTarget;
        updateGainStage (distCurrent);
        reset();
    }

    void reset()
    {
        inputHP.reset(); boosterLP.reset(); couplingHP.reset();
        gainStage.reset(); clipper.reset();
        toneLP.reset(); toneHP.reset(); outputDC.reset();
    }

    // All in 0..1 (knob positions)
    void setDist (double d)  { distTarget = std::clamp (d, 0.0, 1.0); }
    void setTone (double t)  { toneTarget = std::clamp (t, 0.0, 1.0); }
    void setLevel (double l) { levelTarget = std::clamp (l, 0.0, 1.0); }

    void process (float* data, int numSamples)
    {
        // Parameters are ramped across the block; coefficients updated in chunks.
        const double invN = numSamples > 0 ? 1.0 / numSamples : 0.0;
        const double dDist  = (distTarget  - distCurrent)  * invN;
        const double dTone  = (toneTarget  - toneCurrent)  * invN;
        const double dLevel = (levelTarget - levelCurrent) * invN;

        for (int i = 0; i < numSamples; ++i)
        {
            distCurrent  += dDist;
            toneCurrent  += dTone;
            levelCurrent += dLevel;

            if ((i & 15) == 0 && dDist != 0.0)
                updateGainStage (distCurrent);

            data[i] = (float) processSample ((double) data[i]);
        }

        distCurrent = distTarget; toneCurrent = toneTarget; levelCurrent = levelTarget;
        updateGainStage (distCurrent);
    }

private:
    inline double processSample (double in)
    {
        double v = in * kInputVoltsPerFS;

        // --- Transistor booster (≈ +25 dB, rails of a single 9 V supply) ---
        v = inputHP.process (v);
        v = boosterLP.process (v * kBoosterGain);
        v = railClip (v, 3.8, 3.4);
        v = couplingHP.process (v);

        // --- Op-amp gain stage with Dist pot ---
        v = gainStage.process (v);
        v = railClip (v, 3.9, 3.9);

        // --- Hard clipping diodes (with 2.2k/10n RC) ---
        v = clipper.process (v);

        // --- Tone stack: blend between low-pass and high-pass branches ---
        const double lo = toneLP.process (v);
        const double hi = toneHP.process (v);
        v = (1.0 - toneCurrent) * lo + toneCurrent * hi;

        // --- Level pot (audio taper) + output buffer ---
        v *= kOutputScale * levelCurrent * levelCurrent;
        return outputDC.process (v);
    }

    void updateGainStage (double distKnob)
    {
        // 100k log-taper pot: ~10% resistance at half rotation.
        const double taper = (std::pow (10.0, 2.0 * distKnob) - 1.0) / 99.0;
        const double Rd = 100.0e3 * taper;
        constexpr double Rg = 4.7e3, Cg = 0.47e-6, Cf = 100e-12;

        const double RdCf = Rd * Cf, RgCg = Rg * Cg, RdCg = Rd * Cg;
        // H(s) = [(1 + s Rd Cf)(1 + s Rg Cg) + s Rd Cg] / [(1 + s Rd Cf)(1 + s Rg Cg)]
        gainStage.setAnalog (1.0, RdCf + RgCg + RdCg, RdCf * RgCg,
                             1.0, RdCf + RgCg,        RdCf * RgCg, fs);
    }

    static constexpr double kBoosterGain = 17.8; // ≈ +25 dB
    static constexpr double kOutputScale = 5.0;

    double fs = 384000.0;
    double distTarget = 0.5, distCurrent = 0.5;
    double toneTarget = 0.5, toneCurrent = 0.5;
    double levelTarget = 0.5, levelCurrent = 0.5;

    OnePole inputHP, boosterLP, couplingHP, toneLP, toneHP, outputDC;
    Biquad gainStage;
    DiodeClipper clipper;
};

} // namespace ds1
