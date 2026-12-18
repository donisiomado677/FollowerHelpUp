#pragma once
// The ids of the forms the mod makes while the game runs. The engine gives a
// form made then the next id of the loaded save's own created objects
// (FF000800 up), the ids a brewed potion or an enchanted item of that save
// has: a form of ours left there could meet one of them when another save is
// loaded in the same session. Each is moved onto a range of our own instead,
// high above where a save's created objects begin and below Follower
// Tactics' (FF3F0800 up).

#include <cstdint>

namespace RE
{
class TESForm;
}

namespace fhu::game
{

struct IdRange
{
    std::uint32_t first{0};
    std::uint32_t last{0};
    std::uint32_t next{0}; // the next to try; 0 before the first is given
};

// The run orders' packages (RunOrder.cpp).
inline constexpr std::uint32_t kFirstPackageId = 0xFF3E0800;
inline constexpr std::uint32_t kLastPackageId = 0xFF3E0FFF;
// The glows' copied shaders (Glow.cpp).
inline constexpr std::uint32_t kFirstShaderId = 0xFF3E1000;
inline constexpr std::uint32_t kLastShaderId = 0xFF3E10FF;

// A free id of `range`, checked against the forms in memory and against
// what the loaded save holds, and `form` moved onto it. False when the
// range is used up or the form did not take the id: it then keeps the id it
// had. Game thread.
bool GiveOurId(RE::TESForm *form, IdRange &range);

} // namespace fhu::game
