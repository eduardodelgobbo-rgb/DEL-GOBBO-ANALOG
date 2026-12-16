#pragma once
// DSP de Del Gobbo Analog. C++17 puro (sin JUCE) para poder probarlo aislado.
#include <algorithm>
#include <cmath>
#include <vector>

namespace dga
{
constexpr double kPi = 3.14159265358979323846;

enum class Mode { tape = 0, tube = 1, console = 2 };
enum class Speed { ips7_5 = 0, ips15 = 1, ips30 = 2 };

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2 + 1.0e-25;   // evita denormales
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }

    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void setPeak (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * f / fs;
        const double al = std::sin (w) / (2 * q), c = std::cos (w);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setLowPass (double fs, double f, double q)
    {
        const double w = 2 * kPi * std::min (f, 0.45 * fs) / fs;
        const double al = std::sin (w) / (2 * q), c = std::cos (w);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHighPass (double fs, double f, double q)
    {
        const double w = 2 * kPi * f / fs;
        const double al = std::sin (w) / (2 * q), c = std::cos (w);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
};

// Realce de agudos antes de saturar y su inversa exacta despues.
struct Emphasis
{
    double a = 0, g = 0, sPre = 0, sPost = 0;

    void set (double fs, double f, double amount)
    {
        a = 1.0 - std::exp (-2 * kPi * f / fs);
        g = amount * (1.0 - a);
    }
    double pre (double x)
    {
        const double y = (1 + g) * x - g * sPre;
        sPre += a * (x - sPre) + 1.0e-25;
        return y;
    }
    double post (double y)
    {
        const double x = (y + g * sPost) / (1 + g);
        sPost += a * (x - sPost) + 1.0e-25;
        return x;
    }
    void reset() { sPre = sPost = 0; }
};

inline double shapeTape (double x) { return std::tanh (x); }

inline double shapeTube (double x)   // asimetrica: genera armonicos pares
{
    constexpr double bias = 0.35;
    const double t = std::tanh (bias);
    return (std::tanh (x + bias) - t) / (1.0 - t * t);
}

inline double shapeConsole (double x)   // rodilla suave, limpia a bajo nivel
{
    return x / std::pow (1.0 + std::pow (std::abs (x), 2.5), 0.4);
}

inline double maxDriveDb (Mode m)
{
    return m == Mode::tape ? 24.0 : m == Mode::tube ? 30.0 : 18.0;
}

class Saturator
{
public:
    // fs es la frecuencia a la que se llama process() (la sobremuestreada)
    void prepare (double newFs, int numChannels)
    {
        fs = newFs;
        channels.assign ((size_t) numChannels, {});
        smooth = 1.0 - std::exp (-1.0 / (0.02 * fs));
        fadeStep = 1.0 / (0.008 * fs);
        reset();
    }

    void reset()
    {
        mode = targetMode;
        speed = targetSpeed;
        drive = targetDrive;
        mix = targetMix;
        fade = 1.0;
        updateFilters();
    }

    void setParameters (Mode m, Speed s, double drive0to10, double mix0to1)
    {
        targetMode = m;
        targetSpeed = s;
        targetDrive = std::clamp (drive0to10, 0.0, 10.0) / 10.0;
        targetMix = std::clamp (mix0to1, 0.0, 1.0);
    }

    void process (float* const* data, int numChannels, int numSamples)
    {
        const int nc = std::min (numChannels, (int) channels.size());

        for (int i = 0; i < numSamples; ++i)
        {
            drive += smooth * (targetDrive - drive);
            mix += smooth * (targetMix - mix);

            // Cambio de modo o velocidad: fundido a seco, cambiar, volver.
            const bool pending = mode != targetMode
                                 || (targetMode == Mode::tape && speed != targetSpeed);
            if (pending)
            {
                fade -= fadeStep;
                if (fade <= 0.0)
                {
                    fade = 0.0;
                    mode = targetMode;
                    speed = targetSpeed;
                    updateFilters();
                }
            }
            else if (fade < 1.0)
                fade = std::min (1.0, fade + fadeStep);

            const double pre = dbToGain (drive * maxDriveDb (mode));
            const double comp = std::pow (pre, -0.6);   // compensacion parcial de volumen

            for (int ch = 0; ch < nc; ++ch)
            {
                const double dry = data[ch][i];
                const double wet = processWet (channels[(size_t) ch], dry, pre) * comp;
                data[ch][i] = (float) (dry + mix * fade * (wet - dry));
            }
        }
    }

private:
    struct Channel
    {
        Emphasis emphasis;
        Biquad bump, lowPass, dcBlock;
    };

    double processWet (Channel& c, double x, double pre)
    {
        switch (mode)
        {
            case Mode::tape:
            {
                double y = c.emphasis.post (shapeTape (c.emphasis.pre (x) * pre));
                return c.lowPass.process (c.bump.process (y));
            }
            case Mode::tube:    return c.dcBlock.process (shapeTube (x * pre));
            case Mode::console: return shapeConsole (x * pre);
        }
        return x;
    }

    void updateFilters()
    {
        struct Tape { double bumpHz, bumpDb, lowPassHz, emphasis; };
        static constexpr Tape table[] = { {  50.0, 2.5, 11000.0, 1.8 },    // 7.5 ips
                                          {  70.0, 1.8, 16000.0, 1.0 },    // 15 ips
                                          { 120.0, 1.0, 22000.0, 0.5 } };  // 30 ips
        const auto& t = table[(int) speed];

        for (auto& c : channels)
        {
            c.emphasis.set (fs, 4000.0, t.emphasis);
            c.bump.setPeak (fs, t.bumpHz, 0.9, t.bumpDb);
            c.lowPass.setLowPass (fs, t.lowPassHz, 0.707);
            c.dcBlock.setHighPass (fs, 10.0, 0.707);
            c.emphasis.reset(); c.bump.reset(); c.lowPass.reset(); c.dcBlock.reset();
        }
    }

    std::vector<Channel> channels;
    double fs = 176400.0, smooth = 1.0, fadeStep = 1.0, fade = 1.0;
    double drive = 0.0, targetDrive = 0.0, mix = 1.0, targetMix = 1.0;
    Mode mode = Mode::tape, targetMode = Mode::tape;
    Speed speed = Speed::ips15, targetSpeed = Speed::ips15;
};

// Balistica VU: promedio rectificado, ~300 ms al 99 %.
// 0 VU = senoidal con pico a -18 dBFS.
class VuBallistics
{
public:
    static constexpr double referenceDbfs = -18.0;

    void prepare (double fs) { coeff = 1.0 - std::exp (-std::log (100.0) / (0.3 * fs)); state = 0; }
    void push (double x) { state += coeff * (std::abs (x) - state) + 1.0e-25; }
    double vu() const
    {
        const double sinePeak = state * kPi / 2.0;
        return 20.0 * std::log10 (std::max (sinePeak, 1.0e-9)) - referenceDbfs;
    }

private:
    double coeff = 1.0, state = 0.0;
};

// Posicion de la aguja (0..1): lineal en tension, como un VU real.
inline double vuToPosition (double vu)
{
    const double lo = dbToGain (-20.0), hi = dbToGain (3.0);
    return (dbToGain (std::clamp (vu, -20.0, 3.0)) - lo) / (hi - lo);
}
} // namespace dga
