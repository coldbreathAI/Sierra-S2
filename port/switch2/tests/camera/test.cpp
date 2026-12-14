// Standalone C++98. No RenderWare, console SDK or game data required.
#include "SierraCamera.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>

using namespace SierraCamera;

static const float full = (128 * .007f) * (128 * .007f) * (70.0f / 80.0f) / 14.0f;
static int camera, player, car, pad, second;

static bool closeTo(float a, float b, float tolerance = 0.000002f)
{
    return fabsf(a - b) <= tolerance;
}

static void physicalAxes()
{
    Input in;
    assert(!in.Matches(&pad, 0, 0));
    for (int mask = 0; mask < 8; ++mask)
    {
        float a = mask & 1 ? -0.5f : 0.5f;
        float b = mask & 2 ? 0.3f : -0.3f;
        in.Set(&pad, 0.5f, -0.3f, mask & 1, mask & 2, mask & 4, 17, -4);
        assert(in.raw.x == (mask & 4 ? b : a));
        assert(in.raw.y == (mask & 4 ? a : b));
        assert(in.Matches(&pad, 17, -4));
        assert(!in.Matches(&second, 17, -4));
        assert(!in.Matches(&pad, 16, -4));
        assert(!in.Matches(&pad, 17, -5));
        in.pad = NULL;
        assert(!in.Matches(&pad, 17, -4));
    }
}

static void radial()
{
    // Test every two-axis integer pair that fits the legacy pad.
    for (int x = -128; x <= 128; ++x)
        for (int y = -128; y <= 128; ++y)
        {
            Pair raw(x / 128.0f, y / 128.0f), result = Curve(raw);
            const float m = sqrtf(raw.x * raw.x + raw.y * raw.y);
            const float norm = sqrtf(result.x * result.x + result.y * result.y);
            assert(norm <= 1.000001f);
            if (m <= .14f) assert(norm == 0);
            if (m >= .97f) assert(closeTo(norm, 1));
            if (m > .14f) assert(norm > 0);
            assert(closeTo(raw.x * result.y, raw.y * result.x));
            assert(closeTo(Curve(Pair(m, 0)).x, norm));
        }
    float last = 0;
    for (int i = 0; i <= 2000; ++i)
    {
        float x = Curve(Pair(i * .0005f, 0)).x;
        // Normalisation may round by one ULP on the saturated plateau.
        assert(x + 1.2e-7f >= last && x - last < .0011f);
        last = x;
    }
    assert(Curve(Pair(.11f, .11f)).y > 0); // both axes inside the legacy threshold
    assert(Curve(Pair(.08f, .6f)).x > 0); // a fine diagonal correction survives
    assert(Curve(Pair(.97f, 0)).x > .99999f);
    assert(Curve(Pair(.14f, 0)).x == 0);
}

// A 2 s sequence with a hold, reverse, and release. Every sample lasts an
// exact multiple of 200 ms, so all schedules see the same step function.
static Pair sequence(int fps, bool vehicle, bool invert, float amplitude)
{
    Orbit state;
    int tick = 0;
    Pair total;
    const Pair phases[] = {Pair(.63f, .30f), Pair(1, 0), Pair(-.82f, -.7f), Pair(), Pair()};
    for (int p = 0; p < 5; ++p)
    {
        const int steps = fps ? fps * 2 / 5 : 20;
        for (int i = 0; i < steps; ++i)
        {
            float dt = fps ? 50.0f / fps : (i & 1 ? .35f : 1.65f);
            Delta d = state.Step(&camera, &player, ++tick, true, phases[p], invert, vehicle, amplitude, dt);
            assert(d.handled && d.hold >= 0 && d.hold <= 1);
            total.x += d.Yaw(0, dt, .1f);
            total.y += d.turn.y;
            assert(fabsf(d.Yaw(-.2f, dt, .1f)) <= .1f * dt);
            assert(fabsf(d.Yaw(.2f, dt, .1f)) <= .1f * dt);
        }
    }
    assert(state.speed.x == 0 && state.speed.y == 0);
    return total;
}

static void timeResponse()
{
    const int fps[] = {0, 25, 30, 50, 60, 120};
    for (int vehicle = 0; vehicle <= 1; ++vehicle)
    {
        const Pair ref = sequence(30, vehicle, false, full);
        for (unsigned j = 0; j < sizeof(fps) / sizeof(*fps); ++j)
        {
            const Pair v = sequence(fps[j], vehicle, false, full);
            const Pair scaled = sequence(fps[j], vehicle, false, full * .5f);
            const Pair inv = sequence(fps[j], vehicle, true, full);
            assert(closeTo(v.x, ref.x) && closeTo(v.y, ref.y));
            assert(closeTo(scaled.x, .5f * v.x) && closeTo(scaled.y, .5f * v.y));
            assert(closeTo(inv.x, v.x));
            if (!vehicle) assert(closeTo(inv.y, -v.y));
        }
    }
    Orbit state;
    Delta d = state.Step(&camera, &player, 1, true, Pair(1, 0), false, false, full, 1.0f);
    assert(d.turn.x < 0 && d.turn.x > -full && d.hold == 1);
    state.Step(&camera, &player, 2, true, Pair(1, 0), false, false, full, 2.0f);
    assert(-state.speed.x >= .9f * full && -state.speed.x < full);
    state.Step(&camera, &player, 3, true, Pair(), false, false, full, 3.0f);
    assert(-state.speed.x <= .1f * full);
    assert(state.Step(&camera, &player, 4, true, Pair(-1, 0), false, false, full, 1).turn.x > 0);
}

static void contexts()
{
    Orbit state;
    for (int c = 0; c < 6; ++c)
    {
        state.Step(&camera, &player, 10, true, Pair(.8f, -.6f), false, false, full, 1);
        Delta d = state.Step(c == 0 ? &second : &camera, c == 1 ? &car : &player, c == 2 ? 15 : 11,
                             c != 3, Pair(), false, false, c == 4 ? 0 : full, c == 5 ? 0 : 1);
        assert(d.handled == (c < 3));
        assert(!d.turn.x && !d.turn.y && !state.speed.x && !state.speed.y);
    }
    // A wrapping frame counter is continuous.
    state.Step(&camera, &player, UINT_MAX, true, Pair(1, 0), false, false, full, 1);
    assert(state.Step(&camera, &player, 0, true, Pair(), false, false, full, 1).turn.x < 0);
}

int main()
{
    physicalAxes();
    radial();
    timeResponse();
    contexts();
    puts("Sierra camera: 66049 axes, inversion, 25/30/50/60/120 fps, uneven frames and context resets passed");
}

