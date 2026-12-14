#pragma once
// The disc, clip mask, blips and aircraft overlay must agree in physical
// pixels. Keep the pause map projection and other HUD coordinates intact.
#if defined(__SWITCH2__) || defined(SIERRA_FULLHD)
#define RADAR_PIXEL_WIDTH SCALE_HUD_Y(RADAR_HEIGHT)
#define RADAR_SCALE_X(n) SCALE_HUD_Y(n)
#else
#define RADAR_PIXEL_WIDTH SCALE_HUD_X(RADAR_WIDTH)
#define RADAR_SCALE_X(n) SCALE_HUD_X(n)
#endif
