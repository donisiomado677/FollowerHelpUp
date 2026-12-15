#pragma once
// The glow on a follower who cannot help (core/Glow.h): an effect shader,
// played on them for a moment. Nothing of it is saved: before a save, every
// glow of ours still on is ended (ForgetGlowsBeforeSave).

#include "core/Glow.h"


namespace RE
{
class Actor;
}

namespace fhu::game
{

// How a shader of Skyrim.esm is used: as it is, or copied while the game
// runs and given our own texture (assets/Textures/FollowerHelpUp) and colour.
enum class Recolour : unsigned char
{
    None,
    Green,
    Gold
};

// How a copy differs from the plain recolour: its own texture, colour,
// strength, edge or breathing.
struct GoldLook
{
    const char *texture = nullptr; // under Textures/; none: the gold texture
    unsigned int rgb = 0;          // 0xRRGGBB for every colour key; 0: the gold made from red
    unsigned int edgeRgb = 0;      // 0xRRGGBB for the edge alone; 0: as the keys say
    float bright = 1.0f;           // how strong the colour and its alpha are
    float rim = 1.0f;              // how strong the edge is, on top of that
    float pulse = 0.0f;            // how far the alpha breathes, 0 to 1
    float pulseHz = 0.0f;          // and how fast
};

struct GlowShader
{
    const char *name;
    unsigned int formId; // in Skyrim.esm: the shader, or the one copied
    Recolour recolour;
    GoldLook look{};
};

// The switch: the menu's, saved with the distances (core/Distances.h), and
// set from them after each load.
[[nodiscard]] bool GlowOn();
void SetGlowOn(bool on);

// Plays the glow on `actor` for a moment, if the switch is on; `why` is
// what the log says of it (green is both too tired and resting).
// Game thread. Never on the player.
void FlashGlow(RE::Actor *actor, Glow glow, const char *why = nullptr);

// The gold of a help up on `actor` (the helper or the one they raise): kept
// on while `on`, started again if it ended (a save ends it), and let fade
// when not. Game thread; the player too.
struct HoldGlow
{
    double startedAt{-1.0}; // when it was last put on; -1 while it is not
    bool seen{false};       // found among the game's effects once put on
    bool lost{false};       // put on and never found: no more for this help up
};
void KeepHoldGlow(HoldGlow &glow, RE::Actor *actor, bool on, double now);

// Each tick: a gold that outlives its lifetime is ended, and said.
void TickGlows(double now);

// Before the game writes a save: a glow of ours that is still on is ended,
// and points at the shader of Skyrim.esm it was copied from, so that the
// save never names a shader that exists only while the game runs.
void ForgetGlowsBeforeSave();

} // namespace fhu::game
