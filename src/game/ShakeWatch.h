#pragma once
// TEST BUILD ONLY (defeat-anim-2): what moves of the player while they lie
// down, frame by frame, told once a second. In Death Alternative's bleedout
// they tremble where they lie (the user, 2026-12-20), and it is not known
// whether it is the body's place, its heading, the pose or the camera. Changes
// nothing.

namespace fhu::game
{

// Each frame, from the player's update.
void WatchShake();

} // namespace fhu::game
