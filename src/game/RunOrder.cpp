#include "game/RunOrder.h"

#include "game/Addresses.h"
#include "game/Log.h"
#include "game/OwnIds.h"
#include "game/Party.h"
#include "game/PlayerDown.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <string>
#include <vector>

namespace fhu::game
{
namespace
{

// Skyrim.esm's DefaultFollowPlayerRun: Follow template (00019B2C), target
// the player (a single reference, 00000014), radii 128 and 512, Run. Read
// from the file 2026-12-15.
constexpr RE::FormID kSourcePackage = 0x0004B040;
constexpr RE::FormID kFollowTemplate = 0x00019B2C;
constexpr float kSourceNear = 128.0f;
constexpr float kSourceFar = 512.0f;
// Ours: close enough that where the follow stops is inside the reach (200).
constexpr float kNear = 64.0f;
constexpr float kFar = 128.0f;

// Our packages' ids: a range of our own (game/OwnIds.h).
IdRange g_ids{kFirstPackageId, kLastPackageId};

// Making a package failed once it was begun: none is tried again until the
// game is closed, whoever the helper. What failed lies in Skyrim.esm's
// package as another mod left it, or in the engine, and does not change
// within a session; each try would leave one more unfinished package in
// memory. Read by the menu's page too (RunOrderSourceTrouble).
std::atomic<bool> g_cannotMake{false};

// One package per helper, made the first time they are ordered and kept for
// the session; its condition's parameter is the helper while the order
// stands and null otherwise.
struct Made
{
    std::uint32_t helperId{0};
    RE::TESPackage *package{nullptr};
    RE::TESConditionItem *condition{nullptr};
};
std::vector<Made> g_made;

struct Standing
{
    std::uint32_t helperId{0};
    RE::ActorHandle helper;
    RE::TESPackage *package{nullptr};
    int combatStops{0}; // times taken out of combat under it
    bool saidNowhere{false}; // "no array to put it back in" said already
    bool taken{false};       // seen running our package at some look
    double untaken{0.0};     // seconds looked at and not running it, knocked down not counted
    double lastLook{-1.0};
    int slot{-1};            // the combat run's slot (PROBE below); -1: the order in their alias array
    bool holding{false};     // PROBE 2: the slot is the hold package's, by the player
    bool saidNoFight{false}; // "no fight of the engine's" said already
};

std::vector<Standing> g_standing;

// Helpers no order is given to until a load: the package could not be made
// for them.
std::vector<std::uint32_t> g_refused;
// Helpers with no alias array to put the order in, said once each until a
// load, and asked again each run: a follower's alias may be filled later.
std::vector<std::uint32_t> g_saidNoArray;
// Helpers whose order was never taken (LookAtRunOrders): none again until
// the player is up.
std::vector<std::uint32_t> g_notTaken;

// How long an order may stand without the helper ever running our package.
constexpr double kNotTakenSeconds = 3.0;

bool Contains(const std::vector<std::uint32_t> &ids, std::uint32_t id)
{
    return std::ranges::find(ids, id) != ids.end();
}

// Said once each, until a load.
void SayNoArray(RE::Actor *helper, const std::string &what)
{
    if (Contains(g_saidNoArray, helper->GetFormID()))
        return;
    g_saidNoArray.push_back(helper->GetFormID());
    log::info("order: {} {} -- no order (asked again on each run, said once)", NameAndId(helper), what);
}

RE::TESPackage *CreatePackage()
{
    using func_t = RE::TESPackage *(*)(RE::PACKAGE_TYPE);
    static REL::Relocation<func_t> func{addr::kCreatePackage};
    return func(RE::PACKAGE_TYPE::kPackage);
}

// The input `index` of a copied package, as its data object.
std::byte *Input(RE::TESCustomPackageData *data, std::uint16_t index)
{
    if (!data || !data->data.data || index >= data->data.dataSize)
        return nullptr;
    return reinterpret_cast<std::byte *>(data->data.data[index]);
}

float *FloatOf(std::byte *input)
{
    return input ? reinterpret_cast<float *>(input + 0x10) : nullptr;
}

// The package for `helper`, made now if they have none.
Made *PackageFor(RE::Actor *helper)
{
    const std::uint32_t id = helper->GetFormID();
    if (const auto found = std::ranges::find(g_made, id, &Made::helperId); found != g_made.end())
        return &*found;
    if (g_cannotMake.load())
        return nullptr;

    auto *source = RE::TESForm::LookupByID<RE::TESPackage>(kSourcePackage);
    auto *sourceData = source ? skyrim_cast<RE::TESCustomPackageData *>(source->data) : nullptr;
    if (!sourceData || !sourceData->templateParent || sourceData->templateParent->GetFormID() != kFollowTemplate)
    {
        log::warn("order: Skyrim.esm's DefaultFollowPlayerRun ({:08X}) is not the package it should be -- no order",
                  kSourcePackage);
        return nullptr;
    }
    RE::TESPackage *package = CreatePackage();
    // From here on a failure is the last try of the session, and the
    // package left unfinished is moved off the loaded save's ids onto ours
    // (game/OwnIds.h), where no save's own object can meet it.
    const auto giveUp = [&package]() -> Made * {
        g_cannotMake = true;
        const bool moved = package && GiveOurId(package, g_ids);
        log::warn("order: no package is made again until the game is closed -- no order for anyone, the combat area "
                  "draws them over{}",
                  !package ? std::string{}
                           : fmt::format("; the unfinished one is left at {:08X}{}", package->GetFormID(),
                                         moved ? "" : ", the id the game gave it"));
        return nullptr;
    };
    auto *data = package ? skyrim_cast<RE::TESCustomPackageData *>(package->data) : nullptr;
    if (!data)
    {
        log::warn("order: the engine made no package (or one without data) -- no order");
        return giveUp();
    }
    // The engine's own copy: the inputs made anew and given the source's
    // values, the template link, its name map, the procedure tree.
    package->data->Copy(source->data, package);
    if (data->data.dataSize != sourceData->data.dataSize || data->templateParent != sourceData->templateParent ||
        !data->nameMap)
    {
        log::warn("order: the copy of {:08X} is incomplete ({} of {} inputs, template {}, name map {}) -- no order",
                  kSourcePackage, data->data.dataSize, sourceData->data.dataSize,
                  data->templateParent == sourceData->templateParent ? "same" : "OTHER",
                  data->nameMap ? "present" : "ABSENT");
        return giveUp();
    }

    // The source's own flags (its preferred speed, Run; weapons drawn; no
    // combat alert), and the one that matters: the combat AI cannot take
    // the helper back for the fight while the package passes.
    package->packData.packFlags = source->packData.packFlags;
    package->packData.packFlags.set(RE::PACKAGE_DATA::GeneralFlag::kIgnoreCombat);
    package->packData.interruptOverrideType = static_cast<RE::PACK_INTERRUPT_TARGET>(0);
    package->packData.maxSpeed = RE::PACKAGE_DATA::PreferredSpeed::kRun;
    package->packData.foBehaviorFlags = RE::PACKAGE_DATA::InterruptFlag::kNone;
    package->packData.packageSpecificFlags = 0;
    package->combatStyle = nullptr;
    package->ownerQuest = nullptr;

    // The follow radii: inputs 1 and 2 of the source, in the file's order
    // (target, two floats, three bools). Taken only when both read as the
    // file's numbers, then written and read back.
    constexpr std::uint16_t nearAt = 1, farAt = 2;
    float *nearValue = data->data.dataSize > farAt ? FloatOf(Input(data, nearAt)) : nullptr;
    float *farValue = data->data.dataSize > farAt ? FloatOf(Input(data, farAt)) : nullptr;
    if (!nearValue || !farValue || *nearValue != kSourceNear || *farValue != kSourceFar)
    {
        log::warn("order: inputs 1 and 2 of the copy are not the follow radii {:.0f} and {:.0f} -- no order",
                  kSourceNear, kSourceFar);
        return giveUp();
    }
    *nearValue = kNear;
    *farValue = kFar;
    const float nearNow = *nearValue;
    const float farNow = *farValue;

    // GetIsReference(<the helper>) == 1 on the one running it: a pointer
    // compare in the engine, false for everyone while the parameter is null.
    auto *condition = new RE::TESConditionItem();
    condition->next = nullptr;
    condition->data.functionData.function = RE::FUNCTION_DATA::FunctionID::kGetIsReference;
    condition->data.functionData.params[0] = nullptr;
    condition->data.functionData.params[1] = nullptr;
    condition->data.comparisonValue.f = 1.0f;
    condition->data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kEqualTo;
    condition->data.object = RE::CONDITIONITEMOBJECT::kSelf;
    package->packConditions.head = condition;

    if (!GiveOurId(package, g_ids))
    {
        log::warn("order: no free id for the package (it is left at {:08X}) -- no order for anyone until the game "
                  "is closed, the combat area draws them over",
                  package->GetFormID());
        g_cannotMake = true;
        return nullptr;
    }
    log::info("order: package {:08X} made for {} -- copy of {:08X}, {} inputs, radii {:.0f}/{:.0f} (inputs {}, {}), "
              "flags {:08X}",
              package->GetFormID(), NameAndId(helper), kSourcePackage, data->data.dataSize, nearNow, farNow, nearAt,
              farAt, package->packData.packFlags.underlying());
    g_made.push_back({id, package, condition});
    return &g_made.back();
}

// ---------------------------------------------------------------------------
// PROBE, 2026-12-18 (throwaway; unplayed as written). For a helper who is in
// a fight, the run to the fallen player is not the order above but a package
// in the game's own slot for moving in combat: the combat override package
// list. The helper stays in combat; nothing stops their fight.
//
// Read on 1.6.1170 (disassembly, 2026-12-18):
//  - Actor::EvaluatePackage (37401) -> 39114 -> 39213 -> 39207 -> 37172. In
//    37172, an actor with a combat controller whose picked package lacks
//    Ignore Combat is asked 24673, and what that returns replaces the pick.
//    So the list is read at every package pick in a fight, and never out of
//    one.
//  - 24673: the alias data first (12725: each alias of theirs, its list
//    from a global map, walked by 24781), then the character's own list.
//    24781 walks BGSListForm::forms front to back with no lock; the first
//    package passing 29619 wins.
//  - BGSListForm's save (20915) writes only the trailing entries a script
//    added. One at the front does not reach a save.
//
// From Skyrim.esm: PlayerFollowerCombatOverridePackageList (0005C852) is the
// list of the vanilla follower alias, and of eight of the nine aliases of
// Simple Follower Framework. dunBloatedManSindingRunToPlayer (000CE8F2) is
// the game's own "run to the player" in such a list: Travel template
// (00016FAA), near the player within 512, Run, flags 00002000, package
// "interrupt override" byte 4 (the value 186 of the 193 packages in combat
// lists carry, and the one 40079 writes when it starts one).
//
// The list is every follower's, and it is walked without a lock: nothing is
// put in or taken out while the game plays. One package of ours goes first
// in it once, when the data is loaded, and stays. It passes for nobody
// until a helper is written into one of its conditions.
constexpr RE::FormID kCombatList = 0x0005C852;
constexpr RE::FormID kTravelSource = 0x000CE8F2;
constexpr RE::FormID kTravelTemplate = 0x00016FAA;
constexpr std::uint32_t kTravelSourceRadius = 512;
// Ours: inside the reach (200), as the order's radii are.
constexpr std::uint32_t kTravelRadius = 96;
constexpr std::uint8_t kCombatInterrupt = 4;
constexpr std::size_t kSlots = 4;

// PROBE 2, 2026-12-18 (asked by the user after probe play 1: the helper
// arrived under the run, was let go, and went 370 from the player after a
// troll). By the fallen player the helper is not held by our combat area
// but by a second package in the same list: a copy of the followers' own
// PlayerFollowerCombatOverridePackage (0005C851: HoldPosition template
// 000503D0, near the player within 750), radius 150. Under the game's own
// they fight and stay within 750 or 1500 of the player; under ours, 150.
constexpr RE::FormID kHoldSource = 0x0005C851;
constexpr RE::FormID kHoldTemplate = 0x000503D0;
constexpr std::uint32_t kHoldSourceRadius = 750;
constexpr std::uint32_t kHoldRadius = 150;

struct ListPackage
{
    RE::TESPackage *package{nullptr};
    // GetIsReference(<helper>) == 1, OR'd: the helper while it stands for
    // them, null otherwise.
    std::array<RE::TESConditionItem *, kSlots> slots{};
    std::array<std::uint32_t, kSlots> helperOf{};
};
struct CombatRun : ListPackage
{
    RE::BGSListForm *list{nullptr};
};
CombatRun g_combatRun;
ListPackage g_hold;

// Input `index` of a package as a location, or null when it is not one.
RE::PackageLocation *LocationOf(RE::TESCustomPackageData *data, std::uint16_t index)
{
    if (!data || !data->data.data || index >= data->data.dataSize || !data->data.data[index])
        return nullptr;
    auto *input = skyrim_cast<RE::BGSPackageDataLocation *>(data->data.data[index]);
    return input ? input->pointer : nullptr;
}

std::string EntriesOf(const RE::BGSListForm &list)
{
    std::string said;
    for (const RE::TESForm *form : list.forms)
        said += fmt::format("{}{:08X}", said.empty() ? "" : " ", form ? form->GetFormID() : 0u);
    return said.empty() ? std::string{"empty"} : said;
}

bool InList(const RE::BGSListForm &list, const RE::TESForm *form)
{
    return form && std::ranges::find(list.forms, form) != list.forms.end();
}

// The package, made from Skyrim.esm's own. Null when anything is not as it
// was read; said in the log.
RE::TESPackage *MakeListPackage(std::array<RE::TESConditionItem *, kSlots> &slots, RE::FormID sourceId,
                                RE::FormID templateId, std::uint32_t sourceRadius,
                                std::uint32_t radius)
{
    auto *source = RE::TESForm::LookupByID<RE::TESPackage>(sourceId);
    auto *sourceData = source ? skyrim_cast<RE::TESCustomPackageData *>(source->data) : nullptr;
    RE::PackageLocation *sourcePlace = LocationOf(sourceData, 0);
    if (!sourceData || !sourceData->templateParent || sourceData->templateParent->GetFormID() != templateId ||
        !sourcePlace || sourcePlace->locType.get() != RE::PackageLocation::Type::kNearReference ||
        sourcePlace->rad != sourceRadius)
    {
        log::warn("combat run: Skyrim.esm's package {:08X} is not the package it should be (template {:08X}, near "
                  "a reference within {}) -- not made",
                  sourceId, templateId, sourceRadius);
        return nullptr;
    }
    RE::TESPackage *package = CreatePackage();
    auto *data = package ? skyrim_cast<RE::TESCustomPackageData *>(package->data) : nullptr;
    if (!data)
    {
        log::warn("combat run: the engine made no package (or one without data) -- no combat run");
        if (package)
            GiveOurId(package, g_ids);
        return nullptr;
    }
    package->data->Copy(source->data, package);
    RE::PackageLocation *place = LocationOf(data, 0);
    // The copy's own place, not the source's: Sinding's package is not ours
    // to change.
    if (data->data.dataSize != sourceData->data.dataSize || data->templateParent != sourceData->templateParent ||
        !data->nameMap || !place || place == sourcePlace ||
        place->locType.get() != RE::PackageLocation::Type::kNearReference || place->rad != sourceRadius)
    {
        log::warn("combat run: the copy of {:08X} is not as its source ({} of {} inputs, template {}, name map {}, "
                  "place {}) -- no combat run",
                  sourceId, data->data.dataSize, sourceData->data.dataSize,
                  data->templateParent == sourceData->templateParent ? "same" : "OTHER",
                  data->nameMap ? "present" : "ABSENT",
                  !place ? "ABSENT" : place == sourcePlace ? "SHARED with the source" : "other values");
        GiveOurId(package, g_ids);
        return nullptr;
    }
    place->rad = radius;
    if (place->rad != radius || sourcePlace->rad != sourceRadius)
    {
        log::warn("combat run: the radius did not take ({} ours, {} the source's) -- no combat run", place->rad,
                  sourcePlace->rad);
        sourcePlace->rad = sourceRadius;
        GiveOurId(package, g_ids);
        return nullptr;
    }

    // The source's own: its flags, speed, what may interrupt it; and the
    // mark of a package of a combat list. Not Ignore Combat: with it the
    // engine does not ask the list at all (37172).
    package->packData.packFlags = source->packData.packFlags;
    package->packData.packFlags.reset(RE::PACKAGE_DATA::GeneralFlag::kIgnoreCombat);
    package->packData.interruptOverrideType = static_cast<RE::PACK_INTERRUPT_TARGET>(kCombatInterrupt);
    package->packData.maxSpeed = source->packData.maxSpeed;
    package->packData.foBehaviorFlags = source->packData.foBehaviorFlags;
    package->packData.packageSpecificFlags = 0;
    package->combatStyle = nullptr;
    package->ownerQuest = nullptr;

    RE::TESConditionItem *next = nullptr;
    for (std::size_t i = kSlots; i-- > 0;)
    {
        auto *condition = new RE::TESConditionItem();
        condition->next = next;
        condition->data.functionData.function = RE::FUNCTION_DATA::FunctionID::kGetIsReference;
        condition->data.functionData.params[0] = nullptr;
        condition->data.functionData.params[1] = nullptr;
        condition->data.comparisonValue.f = 1.0f;
        condition->data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kEqualTo;
        condition->data.flags.isOR = next != nullptr;
        condition->data.object = RE::CONDITIONITEMOBJECT::kSelf;
        slots[i] = condition;
        next = condition;
    }
    package->packConditions.head = next;

    if (!GiveOurId(package, g_ids))
    {
        log::warn("combat run: no free id for the package (it is left at {:08X}, in no list) -- no combat run",
                  package->GetFormID());
        return nullptr;
    }
    log::info("combat run: package {:08X} made -- copy of {:08X}, {} inputs, near the player within {} (the source's "
              "{}), flags {:08X}, {} helper slots",
              package->GetFormID(), sourceId, data->data.dataSize, place->rad, sourcePlace->rad,
              package->packData.packFlags.underlying(), kSlots);
    return package;
}

std::size_t SlotOf(const ListPackage &of, std::uint32_t helperId)
{
    for (std::size_t i = 0; i < kSlots; ++i)
        if (of.helperOf[i] == helperId)
            return i;
    return kSlots;
}

void ClearSlot(ListPackage &of, int slot)
{
    if (slot < 0 || static_cast<std::size_t>(slot) >= kSlots)
        return;
    if (of.slots[slot])
        of.slots[slot]->data.functionData.params[0] = nullptr;
    of.helperOf[slot] = 0;
}

void SetSlot(ListPackage &of, std::size_t slot, RE::Actor *helper)
{
    of.helperOf[slot] = helper->GetFormID();
    of.slots[slot]->data.functionData.params[0] = helper;
}

using Packages = RE::BSTArray<RE::TESPackage *>;

// Their alias package arrays, as the engine keeps them on the actor. The
// arrays are the engine's: changed under the extra data's write lock only.
template <class Each> void ForEachArray(RE::ExtraAliasInstanceArray &extra, Each each)
{
    for (const RE::BGSRefAliasInstanceData *instance : extra.aliases)
        if (instance && instance->instancedPackages)
            each(*instance, *const_cast<Packages *>(instance->instancedPackages));
}

std::string NameOfArray(const RE::BGSRefAliasInstanceData &instance)
{
    return fmt::format("{:08X} alias {}", instance.quest ? instance.quest->GetFormID() : 0u,
                       instance.alias ? instance.alias->aliasID : 0u);
}

// Every array of theirs, for the log: whose, how long, and which holds the
// package they run now.
std::string Arrays(RE::ExtraAliasInstanceArray &extra, const RE::TESPackage *running)
{
    std::string said;
    ForEachArray(extra, [&](const RE::BGSRefAliasInstanceData &instance, Packages &packages) {
        const bool holds = running && std::ranges::find(packages, running) != packages.end();
        said += fmt::format("{}[{}: {} entries{}]", said.empty() ? "" : " ", NameOfArray(instance), packages.size(),
                            holds ? ", holds the running package" : "");
    });
    return said.empty() ? std::string{"none"} : said;
}

// Out of every array of theirs, wherever it went. Under the lock.
int TakeOutLocked(RE::ExtraAliasInstanceArray &extra, const RE::TESPackage *package)
{
    int taken = 0;
    ForEachArray(extra, [&](const RE::BGSRefAliasInstanceData &, Packages &packages) {
        for (auto it = packages.begin(); it != packages.end();)
            if (*it == package)
            {
                it = packages.erase(it);
                ++taken;
            }
            else
                ++it;
    });
    return taken;
}

int TakeOut(RE::Actor *actor, const RE::TESPackage *package)
{
    auto *extra = actor ? actor->extraList.GetByType<RE::ExtraAliasInstanceArray>() : nullptr;
    if (!extra)
        return 0;
    RE::BSWriteLockGuard guard{extra->lock};
    return TakeOutLocked(*extra, package);
}

// First in the array holding the package they run now, or else the
// fullest; with `everywhere`, first in every array. Under the lock. What
// was done, for the log; empty when there was nowhere to put it.
std::string PutFirst(RE::ExtraAliasInstanceArray &extra, RE::TESPackage *package, const RE::TESPackage *running,
                     bool everywhere)
{
    TakeOutLocked(extra, package);
    Packages *chosen = nullptr;
    bool chosenHolds = false;
    std::string name;
    int put = 0;
    ForEachArray(extra, [&](const RE::BGSRefAliasInstanceData &instance, Packages &packages) {
        if (everywhere)
        {
            packages.insert(packages.begin(), package);
            ++put;
            return;
        }
        const bool holds = running && std::ranges::find(packages, running) != packages.end();
        if (holds && !chosenHolds)
        {
            chosen = &packages;
            chosenHolds = true;
            name = NameOfArray(instance) + ", holds the running package";
        }
        else if (!chosenHolds && (!chosen || packages.size() > chosen->size()))
        {
            chosen = &packages;
            name = NameOfArray(instance) + ", the fullest";
        }
    });
    if (everywhere)
        return put ? fmt::format("all {} arrays", put) : std::string{};
    if (!chosen)
        return {};
    chosen->insert(chosen->begin(), package);
    return name;
}

std::string RunningOf(RE::Actor *actor)
{
    const RE::TESPackage *running = actor ? actor->GetCurrentPackage() : nullptr;
    return running ? fmt::format("{:08X}", running->GetFormID()) : std::string{"none"};
}

void End(Standing &standing, const char *why)
{
    const auto helper = standing.helper.get();
    if (standing.slot >= 0)
    {
        // The package stays in the list; it no longer passes for them.
        ClearSlot(standing.holding ? g_hold : static_cast<ListPackage &>(g_combatRun), standing.slot);
        if (helper)
            helper->EvaluatePackage(true, false);
        log::info("{}: {} let go ({}) -- now running {}, in combat {}; {} run under it",
                  standing.holding ? "hold" : "combat run",
                  helper ? NameAndId(helper.get()) : fmt::format("{:08X}", standing.helperId), why,
                  RunningOf(helper.get()), helper && helper->IsInCombat(),
                  standing.taken ? "it was" : "it was NEVER");
    }
    else
    {
        const auto made = std::ranges::find(g_made, standing.helperId, &Made::helperId);
        if (made != g_made.end() && made->condition)
            made->condition->data.functionData.params[0] = nullptr;
        const int taken = standing.package ? TakeOut(helper.get(), standing.package) : 0;
        if (helper)
            helper->EvaluatePackage(true, false);
        log::info("order: {} let go ({}) -- taken out of {} array(s), now running {}; taken out of combat {} time(s) "
                  "under it",
                  helper ? NameAndId(helper.get()) : fmt::format("{:08X}", standing.helperId), why, taken,
                  RunningOf(helper.get()), standing.combatStops);
    }
    // Nothing of ours may reach a save: the package should be gone from
    // what they run now. Not seen so far; said loudly if it ever is, and
    // asked once more with their AI reset -- on this path alone, which no
    // play has taken yet.
    if (helper && standing.package && helper->GetCurrentPackage() == standing.package)
    {
        log::warn("order: {} still runs our package {:08X} after it was taken back ({}) -- asked again, with their "
                  "AI reset",
                  NameAndId(helper.get()), standing.package->GetFormID(), why);
        helper->EvaluatePackage(true, true);
        if (helper->GetCurrentPackage() == standing.package)
            log::warn("order: {} STILL runs our package {:08X} after the reset", NameAndId(helper.get()),
                      standing.package->GetFormID());
        else
            log::info("order: {} left our package after the reset, now running {}", NameAndId(helper.get()),
                      RunningOf(helper.get()));
    }
}

// Whether the package is in any of the helper's alias arrays. Under the lock.
bool HoldsLocked(RE::ExtraAliasInstanceArray &extra, const RE::TESPackage *package)
{
    bool holds = false;
    ForEachArray(extra, [&](const RE::BGSRefAliasInstanceData &, Packages &packages) {
        holds = holds || std::ranges::find(packages, package) != packages.end();
    });
    return holds;
}

// An order standing whose package is gone from every array of theirs (a
// quest refilled its alias): put first again, once it is seen missing.
void PutBackIfGone(RE::Actor *helper, Standing &standing)
{
    // The combat run's package is in no array of theirs.
    if (!standing.package || standing.slot >= 0)
        return;
    auto *extra = helper->extraList.GetByType<RE::ExtraAliasInstanceArray>();
    if (!extra)
        return;
    std::string where;
    {
        RE::BSWriteLockGuard guard{extra->lock};
        if (HoldsLocked(*extra, standing.package))
            return;
        where = PutFirst(*extra, standing.package, helper->GetCurrentPackage(), false);
    }
    // Nowhere to put it: said once, not on every step.
    if (where.empty())
    {
        if (!standing.saidNowhere)
            log::info("order: {} -- our package is gone from their arrays and there is no array to put it back in",
                      NameAndId(helper));
        standing.saidNowhere = true;
        return;
    }
    helper->EvaluatePackage(true, false);
    log::info("order: {} -- our package was gone from their arrays; put back first in {}, running {} now",
              NameAndId(helper), where, RunningOf(helper));
}

// The package's layout and the engine's calls behind the order were read on
// 1.6.1170 alone, as the combat areas were (game/CombatArea.cpp): on SE and
// VR no order is given, and a follower helps only someone they already
// stand by, as in 0.3.0. Said once.
bool OrdersHere()
{
    static const bool here = [] {
        if (!REL::Module::IsAE() || REL::Module::IsVR())
        {
            log::info("order: not on this version of the game (read on 1.6.1170 only) -- no order to run to the "
                      "fallen player; a follower helps only someone they already stand by");
            return false;
        }
        // Shadow of Skyrim's script revives the player once two followers
        // both read out of combat, and starts their combat again: the order
        // takes them out of it on purpose. Not with it, then: the combat
        // area draws them over, as in 0.3.0. Asked of its plugin, not of its
        // quest (PlayerDown.h).
        if (ShadowOfSkyrimLoaded())
        {
            log::info("order: Shadow of Skyrim is installed -- no order to run to the fallen player (its revive "
                      "reads the followers' combat); the combat area draws them over");
            return false;
        }
        return true;
    }();
    return here;
}

// PROBE: the run as a combat override package, for a helper in a fight of
// the engine's. False when it is not given: the order as before, then.
bool GiveCombatRun(RE::Actor *helper)
{
    if (!g_combatRun.package || !g_combatRun.list)
        return false;
    if (!helper->GetActorRuntimeData().combatController)
    {
        log::info("combat run: {} is in no fight of the engine's (in combat {}) -- the list is not read for them; "
                  "the order as before",
                  NameAndId(helper), helper->IsInCombat());
        return false;
    }
    // Nothing is put into the list while the game plays (it is walked with
    // no lock): gone from it, there is no combat run.
    if (!InList(*g_combatRun.list, g_combatRun.package))
    {
        log::warn("combat run: our package {:08X} is gone from list {:08X} [{}] -- the order as before",
                  g_combatRun.package->GetFormID(), kCombatList, EntriesOf(*g_combatRun.list));
        return false;
    }
    const std::size_t slot = SlotOf(g_combatRun, 0);
    if (slot == kSlots)
    {
        log::info("combat run: {} -- all {} slots are taken; the order as before", NameAndId(helper), kSlots);
        return false;
    }
    const RE::TESPackage *before = helper->GetCurrentPackage();
    SetSlot(g_combatRun, slot, helper);
    helper->EvaluatePackage(true, false);
    Standing standing{helper->GetFormID(), helper->GetHandle(), g_combatRun.package, 0};
    standing.slot = static_cast<int>(slot);
    g_standing.push_back(standing);
    // Whether the list is theirs at all: the package they ran in the fight
    // is one of its entries when it is.
    log::info("combat run: {} runs to the player in the fight -- slot {} of package {:08X}, list {:08X} [{}]; "
              "running {} before ({}), {} now; in combat {}",
              NameAndId(helper), slot, g_combatRun.package->GetFormID(), kCombatList, EntriesOf(*g_combatRun.list),
              before ? fmt::format("{:08X}", before->GetFormID()) : std::string{"none"},
              InList(*g_combatRun.list, before) ? "one of the list's: the list is theirs"
                                                : "NOT one of the list's",
              RunningOf(helper), helper->IsInCombat());
    return true;
}

} // namespace

void InstallCombatRun()
{
    if (!OrdersHere() || g_combatRun.package)
        return;
    auto *list = RE::TESForm::LookupByID<RE::BGSListForm>(kCombatList);
    if (!list)
    {
        log::warn("combat run: PlayerFollowerCombatOverridePackageList ({:08X}) is not there -- no combat run",
                  kCombatList);
        return;
    }
    const std::string before = EntriesOf(*list);
    RE::TESPackage *package =
        MakeListPackage(g_combatRun.slots, kTravelSource, kTravelTemplate, kTravelSourceRadius, kTravelRadius);
    if (!package)
        return;
    // PROBE 2: the hold by the player, second in the list. Without it the
    // area holds them by the player, as before.
    g_hold.package = MakeListPackage(g_hold.slots, kHoldSource, kHoldTemplate, kHoldSourceRadius, kHoldRadius);
    if (g_hold.package)
        list->forms.insert(list->forms.begin(), g_hold.package);
    else
        log::warn("hold: no hold package -- by the fallen player the combat area holds them, as before");
    list->forms.insert(list->forms.begin(), package);
    g_combatRun.package = package;
    g_combatRun.list = list;
    log::info("combat run: PROBE -- package {:08X} put first in list {:08X}, for the session; the list was [{}], is "
              "[{}]. A helper in a fight runs to the fallen player under it, in combat; one in no fight gets the "
              "order as before",
              package->GetFormID(), kCombatList, before, EntriesOf(*list));
}

void LookAtCombatRunList()
{
    if (!g_combatRun.package || !g_combatRun.list)
        return;
    auto &forms = g_combatRun.list->forms;
    const auto found = std::ranges::find(forms, static_cast<RE::TESForm *>(g_combatRun.package));
    if (found == forms.end())
    {
        // A load put the list back as the files have it: first again, here
        // where no fight runs yet.
        if (g_hold.package && !InList(*g_combatRun.list, g_hold.package))
            forms.insert(forms.begin(), g_hold.package);
        forms.insert(forms.begin(), g_combatRun.package);
        log::warn("combat run: our package was gone from list {:08X} after the load -- put first again [{}]",
                  kCombatList, EntriesOf(*g_combatRun.list));
        return;
    }
    log::info("combat run: list {:08X} after the load [{}] -- ours at place {}", kCombatList,
              EntriesOf(*g_combatRun.list), found - forms.begin());
}

const char *RunKindOf(const RE::Actor *helper)
{
    if (!helper)
        return "area only";
    const auto found = std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId);
    if (found == g_standing.end())
        return "area only";
    return found->slot < 0 ? "order" : found->holding ? "hold" : "combat run";
}

bool UnderCombatRun(const RE::Actor *helper)
{
    const auto found =
        helper ? std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId) : g_standing.end();
    return found != g_standing.end() && found->slot >= 0;
}

bool HoldsByPlayer(const RE::Actor *helper)
{
    const auto found =
        helper ? std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId) : g_standing.end();
    return found != g_standing.end() && found->slot >= 0 && found->holding;
}

bool HoldByPlayer(RE::Actor *helper)
{
    if (!helper || helper->IsPlayerRef() || !g_hold.package || !g_combatRun.list ||
        !InList(*g_combatRun.list, g_hold.package))
        return false;
    auto found = std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId);
    if (found != g_standing.end() && (found->slot < 0 || found->holding))
        return found->slot >= 0;
    // Read by the engine in a fight only, as the run is. Not for one who
    // never took the run in this fall: the list is not theirs, and nothing
    // would hold them.
    if (!helper->GetActorRuntimeData().combatController || Contains(g_notTaken, helper->GetFormID()) ||
        Contains(g_refused, helper->GetFormID()))
        return false;
    const std::size_t slot = SlotOf(g_hold, 0);
    if (slot == kSlots)
        return false;
    const std::string before = RunningOf(helper);
    const bool fromRun = found != g_standing.end();
    if (fromRun)
        ClearSlot(g_combatRun, found->slot);
    SetSlot(g_hold, slot, helper);
    helper->EvaluatePackage(true, false);
    if (!fromRun)
    {
        g_standing.push_back({helper->GetFormID(), helper->GetHandle(), g_hold.package, 0});
        found = g_standing.end() - 1;
    }
    found->package = g_hold.package;
    found->slot = static_cast<int>(slot);
    found->holding = true;
    // The take-it clock is the run's: the hold says what it runs each look.
    found->taken = true;
    log::info("hold: {} holds within {} of the player {} -- slot {} of package {:08X}; running {} before, {} now; in "
              "combat {}",
              NameAndId(helper), kHoldRadius, fromRun ? "(arrived under the combat run)" : "(no run before it)",
              slot, g_hold.package->GetFormID(), before, RunningOf(helper), helper->IsInCombat());
    return true;
}

bool RunsOurPackage(RE::Actor *helper)
{
    if (!helper)
        return false;
    const auto found = std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId);
    return found != g_standing.end() && found->package && helper->GetCurrentPackage() == found->package;
}

// PROBE 4 (the user, 2026-12-18): the order takes its helper out of the
// fight, and with every helper out of it the enemies by the downed player
// had nobody to fight: they put their weapons away and pushed against the
// player's body, and followed the player unarmed once raised (seen in play
// 2026-12-18, 19:54-19:57, both helpers ordered at the same look). So one
// helper at a time, and only while another of the party fights on. One who
// travels with a single follower never gets it: their follower runs under
// the area alone. Null when it may be given; else why not.
static const char *WhyNoOrderNow(RE::Actor *helper)
{
    const std::uint32_t id = helper->GetFormID();
    if (std::ranges::any_of(g_standing, [id](const Standing &s) { return s.helperId != id; }))
        return "another follower is under it already -- one at a time";
    for (RE::Actor *other : PartyNearby())
    {
        if (!other || other == helper || other->IsPlayerRef() || other->IsDead() || !other->Is3DLoaded())
            continue;
        const auto *state = other->AsActorState();
        if (state && state->IsBleedingOut())
            continue;
        if (other->IsInCombat())
            return nullptr;
    }
    return "no other follower fights on -- it would leave the enemies nobody to fight";
}

bool OrderRunToPlayer(RE::Actor *helper)
{
    if (!helper || helper->IsPlayerRef() || !OrdersHere())
        return false;
    if (const auto standing = std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId);
        standing != g_standing.end())
    {
        // PROBE: their fight ended on the way, and the list is no longer
        // read for them (the engine asks it in a fight only). The combat
        // run is let go and the order below takes over, as in rc6.
        if (standing->slot < 0 || (helper->GetActorRuntimeData().combatController && !standing->holding))
        {
            PutBackIfGone(helper, *standing);
            return true;
        }
        // PROBE 2: a hold left standing as a new run begins is the run's now.
        if (standing->holding && helper->GetActorRuntimeData().combatController)
        {
            End(*standing, "a run to the player begins");
            g_standing.erase(standing);
            return OrderRunToPlayer(helper);
        }
        End(*standing, "no fight of the engine's any more -- the order instead");
        g_standing.erase(standing);
    }
    if (Contains(g_refused, helper->GetFormID()) || Contains(g_notTaken, helper->GetFormID()))
        return false;
    if (const char *why = WhyNoOrderNow(helper))
    {
        log::info("order: none for {} now: {}", NameAndId(helper), why);
        return false;
    }
    if (GiveCombatRun(helper))
        return true;
    Made *made = PackageFor(helper);
    if (!made)
    {
        g_refused.push_back(helper->GetFormID());
        return false;
    }
    auto *extra = helper->extraList.GetByType<RE::ExtraAliasInstanceArray>();
    if (!extra)
    {
        SayNoArray(helper, "fills no alias");
        return false;
    }
    RE::TESPackage *before = helper->GetCurrentPackage();
    std::string where, arrays;
    {
        RE::BSWriteLockGuard guard{extra->lock};
        arrays = Arrays(*extra, before);
        where = PutFirst(*extra, made->package, before, false);
    }
    if (where.empty())
    {
        SayNoArray(helper, fmt::format("has no alias package array ({})", arrays));
        return false;
    }
    made->condition->data.functionData.params[0] = helper;
    // Out of the fight they are in, so that the package's IgnoreCombat has
    // nothing to give back to the combat AI.
    const bool was = helper->IsInCombat();
    helper->StopCombat();
    const std::string stopped = fmt::format("; combat stopped (in combat {} -> {})", was, helper->IsInCombat());
    helper->EvaluatePackage(true, false);
    g_standing.push_back({made->helperId, helper->GetHandle(), made->package, 1});
    log::info("order: {} runs to the player -- package {:08X} first in {}; running {} before, {} now{}",
              NameAndId(helper), made->package->GetFormID(), where,
              before ? fmt::format("{:08X}", before->GetFormID()) : std::string{"none"}, RunningOf(helper), stopped);
    // Not taken from the one array: the running package comes from
    // elsewhere in their walk. First in all of them, then; the condition
    // passes for this helper alone wherever it lies.
    if (helper->GetCurrentPackage() != made->package)
    {
        {
            RE::BSWriteLockGuard guard{extra->lock};
            where = PutFirst(*extra, made->package, nullptr, true);
        }
        helper->EvaluatePackage(true, false);
        log::info("order: {} did not take it -- now first in {}; running {} now", NameAndId(helper), where,
                  RunningOf(helper));
    }
    return true;
}

std::string RunOrderSourceTrouble()
{
    if (!RE::TESDataHandler::GetSingleton())
        return {};
    auto *source = RE::TESForm::LookupByID<RE::TESPackage>(kSourcePackage);
    auto *sourceData = source ? skyrim_cast<RE::TESCustomPackageData *>(source->data) : nullptr;
    if (!sourceData || !sourceData->templateParent || sourceData->templateParent->GetFormID() != kFollowTemplate)
        return fmt::format("Skyrim.esm's DefaultFollowPlayerRun ({:08X}) has been changed by another mod: followers "
                           "are not ordered to run to you when you fall, the fight draws them over instead.",
                           kSourcePackage);
    if (g_cannotMake.load())
        return fmt::format("The package that orders followers to run to you could not be made (the log says why; "
                           "another mod may have changed Skyrim.esm's DefaultFollowPlayerRun, {:08X}): followers are "
                           "not ordered to run to you when you fall, the fight draws them over instead.",
                           kSourcePackage);
    return {};
}

bool RunOrdersAvailable()
{
    return OrdersHere() && !g_cannotMake.load();
}

bool UnderRunOrder(const RE::Actor *helper)
{
    return helper && std::ranges::any_of(g_standing, [id = helper->GetFormID()](const Standing &s) {
               return s.helperId == id;
           });
}

bool InFight(RE::Actor *actor)
{
    return actor && (actor->IsInCombat() || UnderRunOrder(actor));
}

void EndRunOrder(std::uint32_t helperId, const char *why)
{
    const auto found = std::ranges::find(g_standing, helperId, &Standing::helperId);
    if (found == g_standing.end())
        return;
    End(*found, why);
    g_standing.erase(found);
}

void RefuseRunOrderThisFall(std::uint32_t helperId, const char *why)
{
    const auto found = std::ranges::find(g_standing, helperId, &Standing::helperId);
    if (found == g_standing.end())
        return;
    End(*found, why);
    g_standing.erase(found);
    if (!Contains(g_notTaken, helperId))
        g_notTaken.push_back(helperId);
}

bool RunOrderOpenTo(std::uint32_t helperId)
{
    return !Contains(g_refused, helperId) && !Contains(g_notTaken, helperId);
}

bool CoversOnTheWay(const RE::Actor *helper)
{
    return UnderRunOrder(helper);
}

void KeepOrderedOutOfCombat()
{
    if (g_standing.empty())
        return;
    // Counted, not logged: the line that lets them go says how many times.
    for (Standing &standing : g_standing)
    {
        const auto helper = standing.helper.get();
        // Under the combat run they stay in the fight: that is the probe.
        if (standing.slot >= 0 || !helper || !helper->IsInCombat())
            continue;
        ++standing.combatStops;
        helper->StopCombat();
    }
}

void EndAllRunOrders(const char *why)
{
    for (Standing &standing : g_standing)
        End(standing, why);
    g_standing.clear();
    // No slot outlives its run.
    for (std::size_t i = 0; i < kSlots; ++i)
    {
        ClearSlot(g_combatRun, static_cast<int>(i));
        ClearSlot(g_hold, static_cast<int>(i));
    }
}

std::vector<std::uint32_t> LookAtRunOrders(double now, bool playerDown)
{
    std::vector<std::uint32_t> dropped;
    if (!playerDown)
        g_notTaken.clear();
    for (auto it = g_standing.begin(); it != g_standing.end();)
    {
        Standing &standing = *it;
        const auto helper = standing.helper.get();
        const double since = standing.lastLook < 0.0 ? 0.0 : now - standing.lastLook;
        standing.lastLook = now;
        if (helper && !standing.taken && helper->GetCurrentPackage() == standing.package)
            standing.taken = true;
        if (!helper || standing.taken)
        {
            ++it;
            continue;
        }
        // Knocked down or flying: no package runs, theirs or ours.
        const auto *state = helper->AsActorState();
        const bool knocked = (state && state->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal) ||
                             helper->IsInRagdollState();
        // The combat run is read by the engine in a fight only: out of one
        // the clock stands, said once.
        const bool noFight = standing.slot >= 0 && !helper->GetActorRuntimeData().combatController;
        // (A hold is marked taken as it is given, and does not come here.)
        if (noFight && !standing.saidNoFight)
        {
            standing.saidNoFight = true;
            log::info("combat run: {} is in no fight of the engine's now (running {}) -- the list is not read for "
                      "them; the wait for them to take it stands still",
                      NameAndId(helper.get()), RunningOf(helper.get()));
        }
        if (!knocked && !noFight)
            standing.untaken += since;
        if (standing.untaken < kNotTakenSeconds)
        {
            ++it;
            continue;
        }
        const std::string running = RunningOf(helper.get());
        const bool combatRun = standing.slot >= 0;
        End(standing, "never taken");
        log::warn("{}: {} did not run it in {:.0f} s (running {}) -- none for them until the player is up; "
                  "the combat area draws them over",
                  combatRun ? "combat run" : "order", NameAndId(helper.get()), kNotTakenSeconds, running);
        g_notTaken.push_back(standing.helperId);
        dropped.push_back(standing.helperId);
        it = g_standing.erase(it);
    }
    return dropped;
}

void ForgetRunOrderRefusals()
{
    g_refused.clear();
    g_saidNoArray.clear();
    g_notTaken.clear();
}

std::size_t RunOrderCount()
{
    return g_standing.size();
}

std::uint32_t RunOrderHelperAt(std::size_t index)
{
    return index < g_standing.size() ? g_standing[index].helperId : 0;
}

} // namespace fhu::game
