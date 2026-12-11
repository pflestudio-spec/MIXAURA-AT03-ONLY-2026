#include "../Source/DSP/CircularBuffer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
double reference (double x) noexcept
{
    return 0.001 * x * x * x - 0.002 * x * x + 0.0075 * x + 0.2;
}
}

int main()
{
    aura::CircularBuffer buffer;
    buffer.setSize (256);

    // Populate a continuous absolute-index range that crosses the ring boundary.
    for (int64_t i = -48; i <= 48; ++i)
        buffer.write (i, static_cast<float> (reference (static_cast<double> (i))));

    double maxError = 0.0;
    for (int step = -400; step <= 400; ++step)
    {
        const double x = static_cast<double> (step) / 10.0;
        const double got = buffer.readInterpolated (x);
        const double expected = reference (x);
        maxError = std::max (maxError, std::abs (got - expected));
    }

    // Exact integer reads must remain exact (within float storage precision).
    double integerError = 0.0;
    for (int i = -40; i <= 40; ++i)
        integerError = std::max (integerError,
            std::abs (static_cast<double> (buffer.readInterpolated (static_cast<double> (i)))
                      - reference (static_cast<double> (i))));

    // A sharp transient must not create an interpolated value outside the local
    // four-sample envelope (a common source of rough clicks in granular shifters).
    aura::CircularBuffer transient;
    transient.setSize (32);
    const float impulse[] = { 0.0f, 0.1f, 1.0f, -0.15f, 0.0f, 0.0f };
    for (int i = 0; i < 6; ++i) transient.write (i, impulse[i]);
    bool bounded = true;
    for (int i = 1; i <= 3; ++i)
    {
        const float lo = std::min (std::min (impulse[i - 1], impulse[i]),
                                   std::min (impulse[i + 1], impulse[i + 2]));
        const float hi = std::max (std::max (impulse[i - 1], impulse[i]),
                                   std::max (impulse[i + 1], impulse[i + 2]));
        for (int k = 1; k < 10; ++k)
        {
            const float v = transient.readInterpolated (i + k / 10.0);
            bounded = bounded && v >= lo - 1.0e-6f && v <= hi + 1.0e-6f;
        }
    }

    const bool ok = maxError < 2.0e-4 && integerError < 2.0e-5 && bounded;
    std::printf ("[%s] Cubic interpolation across ring wrap: max error %.8f, integer error %.8f\n",
                 ok ? "PASS" : "FAIL", maxError, integerError);
    std::printf ("[%s] Transient interpolation stays inside local sample envelope\n",
                 bounded ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
