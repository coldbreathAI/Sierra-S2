#pragma once

#include <stddef.h>
#include <math.h>

// Sierra's manual orbit is separate from movement, scripts and weapon aiming.
// Inputs are the physical stick [-1,1], before the port's per-axis dead zones.
// The game advances 50 timer units per second. Angles are in radians.
namespace SierraCamera
{
struct Pair
{
    float x, y;
    Pair(float x_ = 0, float y_ = 0) : x(x_), y(y_) {}
};

struct Input
{
    const void *pad;
    Pair raw;
    int legacyX, legacyY;

    Input() : pad(NULL), legacyX(0), legacyY(0) {}

    void Set(const void *owner, float x, float y, bool flipX, bool flipY, bool swap,
             int padX, int padY)
    {
        if (flipX) x = -x;
        if (flipY) y = -y;
        pad = owner;
        raw = swap ? Pair(y, x) : Pair(x, y);
        legacyX = padX;
        legacyY = padY;
    }

    bool Matches(const void *owner, int x, int y) const
    {
        return pad && pad == owner && legacyX == x && legacyY == y;
    }
};

extern Input physical;

inline Pair Curve(Pair v)
{
    const float inner = 0.14f, outer = 0.97f;
    const float r2 = v.x * v.x + v.y * v.y;
    if (!(r2 > inner * inner)) return Pair();
    const float r = sqrtf(r2);
    const float t = r >= outer ? 1.0f : (r - inner) / (outer - inner);
    // Keep fine adjustments even on diagonals. Ease out of the dead zone over
    // the first 5% of travel, then accelerate continuously towards full speed.
    const float u = t < 0.05f ? t * 20.0f : 1.0f;
    const float response = t * (0.25f + 0.75f * t) * (u * (2.0f - u));
    return Pair(v.x * (response / r), v.y * (response / r));
}

inline float Limit(float v, float cap)
{
    return v < -cap ? -cap : (v > cap ? cap : v);
}

struct Delta
{
    bool handled;
    Pair turn;
    float hold;
    Delta() : handled(false), hold(0) {}

    float Yaw(float autoSpeed, float step, float cap) const
    {
        const float total = step * autoSpeed + turn.x;
        return handled ? Limit(total, cap * step) : total;
    }
};

struct Orbit
{
    const void *camera, *subject;
    unsigned frame;
    Pair speed;

    Orbit() : camera(NULL), subject(NULL), frame(0) {}

    Delta Step(const void *cam, const void *target, unsigned now, bool enabled,
               Pair raw, bool invertLook, bool vehicle, float fullSpeed, float dt)
    {
        Delta d;
        if (!enabled || !(dt > 0) || !(fullSpeed > 0))
        {
            camera = NULL;
            speed = Pair();
            return d;
        }
        // Never carry angular momentum between camera modes, targets or cuts.
        if (camera != cam || subject != target || now - frame != 1)
            speed = Pair();
        frame = now;
        camera = cam;
        subject = target;
        d.handled = true;
        const Pair v = Curve(raw);
        if (!v.x && !v.y && !speed.x && !speed.y) return d;
        // Reduce the automatic swing while the player is orbiting horizontally.
        d.hold = Limit(fabsf(v.x) * 5.0f, 1.0f);
        Pair wanted(-v.x * fullSpeed, (invertLook ? -v.y : v.y) * fullSpeed * 0.6f);
        if (vehicle && wanted.y > 0) wanted.y *= 0.5f;

        // Integrate a first-order response exactly over the frame, including
        // acceleration and release. A 26 ms time constant gives 90% in 60 ms.
        // Feed this angle straight to the orbit, bypassing legacy stick inertia.
        const float tau = 1.3f;
        const float k = 1.0f - expf(-dt / tau);
        const float dx = (wanted.x - speed.x) * k;
        const float dy = (wanted.y - speed.y) * k;
        d.turn = Pair(wanted.x * dt - tau * dx, wanted.y * dt - tau * dy);
        speed.x += dx;
        speed.y += dy;
        if (!wanted.x && fabsf(speed.x) < 1e-7f) speed.x = 0;
        if (!wanted.y && fabsf(speed.y) < 1e-7f) speed.y = 0;
        return d;
    }
};
}

