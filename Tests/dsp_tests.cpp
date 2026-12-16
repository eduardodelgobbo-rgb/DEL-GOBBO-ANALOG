#include "../Source/SaturationDSP.h"
#include <cstdio>
#include <initializer_list>

using namespace dga;
static int failures = 0;
static void check (bool ok, const char* name)
{
    std::printf ("%s  %s\n", ok ? "OK   " : "FALLA", name);
    if (! ok) ++failures;
}

static constexpr double fs = 192000.0;
static constexpr int N = 192000;

static std::vector<float> run (Mode m, Speed s, double drive, double mix, double freq, double amp)
{
    Saturator sat;
    sat.setParameters (m, s, drive, mix);
    sat.prepare (fs, 1);
    std::vector<float> x ((size_t) N);
    for (int i = 0; i < N; ++i) x[(size_t) i] = (float) (amp * std::sin (2 * kPi * freq * i / fs));
    float* p[] = { x.data() };
    sat.process (p, 1, N);
    return x;
}

static double level (const std::vector<float>& x, double freq)   // amplitud en el 2do medio segundo
{
    double re = 0, im = 0;
    const int start = N / 2, len = N - start;
    for (int i = start; i < N; ++i)
    {
        re += x[(size_t) i] * std::cos (2 * kPi * freq * i / fs);
        im += x[(size_t) i] * std::sin (2 * kPi * freq * i / fs);
    }
    return 2.0 * std::sqrt (re * re + im * im) / len;
}

int main()
{
    for (auto m : { Mode::tape, Mode::tube, Mode::console })
    {
        const auto lo = run (m, Speed::ips15, 1, 1, 1000, 0.25);
        const auto hi = run (m, Speed::ips15, 10, 1, 1000, 0.25);
        const double thdLo = (level (lo, 2000) + level (lo, 3000)) / level (lo, 1000);
        const double thdHi = (level (hi, 2000) + level (hi, 3000)) / level (hi, 1000);
        std::printf ("modo %d: THD(2+3) drive1=%.4f drive10=%.4f, nivel drive10=%.3f\n",
                     (int) m, thdLo, thdHi, level (hi, 1000));
        check (thdHi > thdLo, "mas drive, mas distorsion");

        bool bounded = true;
        for (float v : run (m, Speed::ips7_5, 10, 1, 100, 4.0)) bounded &= std::isfinite (v) && std::abs (v) < 3.0f;
        check (bounded, "salida finita y acotada con entrada extrema");

        const auto dry = run (m, Speed::ips15, 10, 0, 1000, 0.5);
        bool same = true;
        for (int i = 0; i < N; ++i)
            same &= std::abs (dry[(size_t) i] - (float) (0.5 * std::sin (2 * kPi * 1000 * i / fs))) < 1.0e-6f;
        check (same, "mix 0 % deja la senal intacta");
    }

    const auto tube = run (Mode::tube, Speed::ips15, 6, 1, 1000, 0.25);
    check (level (tube, 2000) > level (run (Mode::console, Speed::ips15, 6, 1, 1000, 0.25), 2000) * 10,
           "TUBE genera 2do armonico");
    double dc = 0;
    for (int i = N / 2; i < N; ++i) dc += tube[(size_t) i];
    check (std::abs (dc / (N / 2)) < 0.002, "TUBE sin offset DC");

    const double h75 = level (run (Mode::tape, Speed::ips7_5, 0, 1, 15000, 0.02), 15000);
    const double h15 = level (run (Mode::tape, Speed::ips15, 0, 1, 15000, 0.02), 15000);
    const double h30 = level (run (Mode::tape, Speed::ips30, 0, 1, 15000, 0.02), 15000);
    std::printf ("15 kHz: 7.5=%.4f 15=%.4f 30=%.4f\n", h75, h15, h30);
    check (h75 < h15 && h15 < h30, "mas velocidad, mas agudos");

    // La velocidad no debe afectar TUBE ni CONSOLE
    for (auto m : { Mode::tube, Mode::console })
        check (run (m, Speed::ips7_5, 5, 1, 1000, 0.3) == run (m, Speed::ips30, 5, 1, 1000, 0.3),
               "velocidad ignorada fuera de TAPE");

    {   // cambio de modo en caliente sin saltos bruscos
        Saturator sat;
        sat.setParameters (Mode::tape, Speed::ips15, 7, 1);
        sat.prepare (fs, 1);
        float previous = 0, maxStep = 0;
        for (int i = 0; i < N; ++i)
        {
            if (i == N / 3)     sat.setParameters (Mode::tube, Speed::ips15, 7, 1);
            if (i == 2 * N / 3) sat.setParameters (Mode::console, Speed::ips15, 7, 1);
            float v = (float) (0.5 * std::sin (2 * kPi * 100 * i / fs));
            float* p[] = { &v };
            sat.process (p, 1, 1);
            if (i > 0) maxStep = std::max (maxStep, std::abs (v - previous));
            previous = v;
        }
        std::printf ("salto maximo entre muestras: %.5f\n", maxStep);
        check (maxStep < 0.02f, "cambio de modo sin click");
    }

    VuBallistics vu;
    vu.prepare (48000);
    const double amp = dbToGain (-18.0);
    for (int i = 0; i < 14400; ++i) vu.push (amp * std::sin (2 * kPi * 1000 * i / 48000.0));
    const double at300 = vu.vu();
    for (int i = 14400; i < 96000; ++i) vu.push (amp * std::sin (2 * kPi * 1000 * i / 48000.0));
    std::printf ("VU: 300 ms=%.2f final=%.2f\n", at300, vu.vu());
    check (std::abs (vu.vu()) < 0.2 && std::abs (at300) < 0.3, "VU calibrado y con balistica de 300 ms");
    check (vuToPosition (-20) == 0.0 && vuToPosition (3) == 1.0, "escala VU de -20 a +3");

    std::printf ("\n%d fallas\n", failures);
    return failures == 0 ? 0 : 1;
}
