// Kompresor gaya FET 76: detektor feedback, attack cepat, release bergantung program.
// Kode orisinal, C++ murni.
#pragma once
#include <cmath>
#include <algorithm>

namespace sevenfet {

struct Settings
{
    float input = -18, output = -18;          // posisi knob dB; -18 = netral
    float attackMs = 1, releaseSec = 1, threshold = -20, mix = 1;
    int   ratio = 1;                          // 0=2:1, 1=4:1, 2=8:1, 3=12:1, 4=ALL
    bool  power = true, sidechainHp = false;
};

class Compressor
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        smooth = 1.0 - coef (0.02);
        hpCoef = std::exp (-2.0 * pi * 100.0 / sr);
        dcCoef = std::exp (-2.0 * pi * 5.0 / sr);
        reset();
    }

    void reset()
    {
        env = slow = 0;
        inGain = outGain = 1;
        for (int c = 0; c < 2; ++c) last[c] = hpX[c] = hpY[c] = dcX[c] = dcY[c] = 0;
        first = true;
    }

    void update (const Settings& s)
    {
        set = s;
        inTarget  = std::pow (10.0, (s.input + 18.0) / 20.0);
        outTarget = std::pow (10.0, (s.output + 18.0) / 20.0);
        attack  = coef (0.001 * s.attackMs);
        release = coef (s.releaseSec / 3.0);              // waktu knob = pemulihan ~95%
        slowUp  = coef (0.4);
        slowDn  = coef (s.releaseSec);
        const double ratios[] = { 2, 4, 8, 12, 20 };
        ratio = ratios[std::clamp (s.ratio, 0, 4)];
        if (first) { inGain = inTarget; outGain = outTarget; first = false; }
    }

    void process (float& l, float& r)
    {
        if (! set.power) return;
        inGain  += smooth * (inTarget - inGain);
        outGain += smooth * (outTarget - outGain);

        // Detektor feedback membaca sinyal setelah elemen FET.
        double det = 0;
        for (int c = 0; c < 2; ++c)
        {
            hpY[c] = hpCoef * (hpY[c] + last[c] - hpX[c]);
            hpX[c] = last[c];
            det = std::max (det, std::abs (set.sidechainHp ? hpY[c] : last[c]));
        }

        const bool all = set.ratio == 4;
        const double knee = all ? 2.0 : 6.0;
        const double over = 20.0 * std::log10 (det + 1.0e-9) - (set.threshold - (all ? 4.0 : 0.0));
        double shaped = 0;
        if (over >= knee * 0.5)      shaped = over;
        else if (over > -knee * 0.5) shaped = (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
        // Di loop feedback, rasio R dicapai dengan kemiringan R - 1.
        const double target = std::min (shaped * (ratio - 1.0), 48.0);

        // Attack diskalakan dengan penguatan loop agar stabil dan sesuai angka knob.
        const double a = 1.0 - (1.0 - attack) / (1.0 + 0.5 * (ratio - 1.0));
        env += (1.0 - (target > env ? a : release)) * (target - env);
        const double memory = 0.6 * env;                  // ekor lambat setelah peredaman panjang
        slow += (1.0 - (memory > slow ? slowUp : slowDn)) * (memory - slow);
        const double gr = std::max (env, slow);
        grDb = gr;

        const double g = std::pow (10.0, -gr / 20.0);
        // Semakin dalam peredaman, semakin terasa warna FET; mode ALL paling kotor.
        const double bias = (all ? 0.22 : 0.08) + 0.004 * std::min (gr, 24.0);
        const double drive = all ? 0.9 : 0.5;
        const double t = std::tanh (bias);

        float* io[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const double dry = *io[c];
            const double comp = dry * inGain * g;
            last[c] = comp;
            const double y = (std::tanh (drive * comp + bias) - t) / (drive * (1.0 - t * t));
            const double out = y - dcX[c] + dcCoef * dcY[c];
            dcX[c] = y; dcY[c] = out;
            *io[c] = (float) (set.mix * out * outGain + (1.0 - set.mix) * dry);
        }
    }

    float gainReductionDb() const { return set.power ? (float) grDb : 0.0f; }
    double inputGain() const      { return set.power ? inGain : 1.0; }

private:
    static constexpr double pi = 3.14159265358979323846;
    double coef (double seconds) const { return std::exp (-1.0 / (seconds * sr)); }

    Settings set;
    double sr = 96000, smooth = 0, hpCoef = 0, dcCoef = 0;
    double attack = 0, release = 0, slowUp = 0, slowDn = 0, ratio = 4;
    double env = 0, slow = 0, grDb = 0, inGain = 1, outGain = 1, inTarget = 1, outTarget = 1;
    double last[2] {}, hpX[2] {}, hpY[2] {}, dcX[2] {}, dcY[2] {};
    bool first = true;
};

} // namespace sevenfet
