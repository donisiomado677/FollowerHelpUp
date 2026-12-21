#pragma once
// The camera while the player lies down by the own fall. The game's own
// bleedout camera circles the player at a fixed distance and height, on a
// heading it picks at random, and reads no look input: the player could not
// look round. Here the mouse and the right stick turn it (core/DownCamera.h),
// while the own fall has the player down (game/OwnFall.h, OwnFallLying). The
// game still begins and ends that camera itself -- going down, standing up,
// first person before and after -- and every other bleedout is left alone.
// SE and AE; nothing on VR.

namespace fhu::game
{

// Once, after the game's data is loaded.
void InstallDownCamera();

} // namespace fhu::game
