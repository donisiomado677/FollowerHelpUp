#include "game/RunOrder.h"

#include "game/Addresses.h"
#include "game/Log.h"
#include "game/Party.h"
#include "game/Settings.h"

#include <algorithm>
#include <chrono>
#include <cstring>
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

// Our packages' ids: a range of our own, high above where a save's created
// objects begin (FF000800) and below Follower Tactics' (FF3F0800 up).
constexpr RE::FormID kFirstId = 0xFF3E0800;
constexpr RE::FormID kLastId = 0xFF3E0FFF;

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
    int combatStops{0}; // RunOrder 3 and 4: times taken out of combat under it
    std::chrono::steady_clock::time_point saidAt{}; // the last "back in combat" line
    bool saidNowhere{false}; // "no array to put it back in" said already
};

// [Probe] RunOrder 3 and 4: the order takes them out of the fight. And 5,
// the hybrid: its order, when it is given, is 3's (core/HybridRun.h).
bool StopsCombat()
{
    const int mode = CurrentSettings().runOrder;
    return mode == 3 || mode == 4 || mode == 5;
}
std::vector<Standing> g_standing;

// Helpers no order is given to this session, each said once: the package
// could not be made for them, or they have no alias array to put it in.
std::vector<std::uint32_t> g_refused;

RE::TESPackage *CreatePackage()
{
    using func_t = RE::TESPackage *(*)(RE::PACKAGE_TYPE);
    static REL::Relocation<func_t> func{addr::kCreatePackage};
    return func(RE::PACKAGE_TYPE::kPackage);
}

// A free id of our range, checked against the forms in memory and against
// what the loaded save holds, and the form moved onto it.
bool GiveOurId(RE::TESForm *form)
{
    static RE::FormID next = kFirstId;
    auto *save = RE::BGSSaveLoadGame::GetSingleton();
    while (next <= kLastId && (RE::TESForm::LookupByID(next) || (save && save->IsFormIDInUse(next))))
        ++next;
    if (next > kLastId)
        return false;
    const RE::FormID id = next++;
    form->SetFormID(id, false);
    return form->GetFormID() == id && RE::TESForm::LookupByID(id) == form;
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

// What a reference-like word stands for, by comparing it with the player:
// as a form pointer, as a handle, as a form id. Nothing is followed.
std::string WordSays(std::uint64_t word)
{
    auto *player = RE::PlayerCharacter::GetSingleton();
    if (!player)
        return "?";
    const auto low = static_cast<std::uint32_t>(word);
    if (word == reinterpret_cast<std::uint64_t>(player))
        return "the player (pointer)";
    if (low != 0 && low == player->GetHandle().native_handle())
        return "the player (handle)";
    if (low == 0x14)
        return "the player (form id)";
    if (low != 0)
        if (const auto ref = RE::TESObjectREFR::LookupByHandle(low))
            return fmt::format("handle of {:08X}", ref->GetFormID());
    return "not the player";
}

// The inputs of a DefaultFollowPlayerRun copy, for the log, by their place
// in the file (single reference, two floats, three bools) and their name in
// the template's map; no virtual of the input objects is called. The
// target: its PackageTarget's type and what its word stands for.
std::string Inputs(RE::TESCustomPackageData *data)
{
    std::string said;
    for (std::uint16_t i = 0; data && data->data.data && i < data->data.dataSize; ++i)
    {
        auto *bytes = reinterpret_cast<std::byte *>(data->data.data[i]);
        if (!bytes)
            continue;
        const std::int8_t uid = data->data.uids ? data->data.uids[i] : -1;
        std::string name = "?";
        if (data->nameMap)
            for (const auto &entry : data->nameMap->nameMap)
                if (entry.uid == uid)
                    name = entry.name.c_str();
        std::string value;
        if (i == 0)
        {
            if (auto *target = *reinterpret_cast<RE::PackageTarget **>(bytes + 0x10))
            {
                std::uint64_t word = 0;
                std::memcpy(&word, reinterpret_cast<std::byte *>(target) + 0x08, sizeof(word));
                value = fmt::format("target type {}, word {:016X} = {}, value {}", static_cast<int>(target->targType),
                                    word, WordSays(word), target->value);
            }
            else
                value = "no target";
        }
        else if (i == 1 || i == 2)
            value = fmt::format("{:.0f}", *reinterpret_cast<float *>(bytes + 0x10));
        said += fmt::format("{}[{} {} (uid {}){}{}]", said.empty() ? "" : " ", i, name, uid, value.empty() ? "" : ": ",
                            value);
    }
    return said;
}

// The package for `helper`, made now if they have none.
Made *PackageFor(RE::Actor *helper)
{
    const std::uint32_t id = helper->GetFormID();
    if (const auto found = std::ranges::find(g_made, id, &Made::helperId); found != g_made.end())
        return &*found;

    auto *source = RE::TESForm::LookupByID<RE::TESPackage>(kSourcePackage);
    auto *sourceData = source ? skyrim_cast<RE::TESCustomPackageData *>(source->data) : nullptr;
    if (!sourceData || !sourceData->templateParent || sourceData->templateParent->GetFormID() != kFollowTemplate)
    {
        log::warn("order: Skyrim.esm's DefaultFollowPlayerRun ({:08X}) is not the package it should be -- no order",
                  kSourcePackage);
        return nullptr;
    }
    RE::TESPackage *package = CreatePackage();
    auto *data = package ? skyrim_cast<RE::TESCustomPackageData *>(package->data) : nullptr;
    if (!data)
    {
        log::warn("order: the engine made no package (or one without data) -- no order");
        return nullptr;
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
        return nullptr;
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
        return nullptr;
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

    if (!GiveOurId(package))
    {
        log::warn("order: no free id for the package -- no order");
        return nullptr;
    }
    log::info("order: package {:08X} made for {} -- copy of {:08X}, {} inputs, radii {:.0f}/{:.0f} (inputs {}, {}), "
              "flags {:08X}",
              package->GetFormID(), NameAndId(helper), kSourcePackage, data->data.dataSize, nearNow, farNow, nearAt,
              farAt, package->packData.packFlags.underlying());
    log::info("order: inputs of the source {:08X}: {}", kSourcePackage, Inputs(sourceData));
    log::info("order: inputs of the copy {:08X}: {}", package->GetFormID(), Inputs(data));
    g_made.push_back({id, package, condition});
    return &g_made.back();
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
    // Nothing of ours may reach a save: the package should be gone from
    // what they run now. Not seen so far; said loudly if it ever is.
    if (helper && standing.package && helper->GetCurrentPackage() == standing.package)
        log::warn("order: {} still runs our package {:08X} after it was taken back ({})", NameAndId(helper.get()),
                  standing.package->GetFormID(), why);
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
    if (!standing.package)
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

} // namespace

bool OrderRunToPlayer(RE::Actor *helper)
{
    if (!helper || helper->IsPlayerRef())
        return false;
    if (const auto standing = std::ranges::find(g_standing, helper->GetFormID(), &Standing::helperId);
        standing != g_standing.end())
    {
        PutBackIfGone(helper, *standing);
        return true;
    }
    // RunOrder 4: no package, only out of the fight.
    if (CurrentSettings().runOrder == 4)
    {
        const bool was = helper->IsInCombat();
        helper->StopCombat();
        g_standing.push_back({helper->GetFormID(), helper->GetHandle(), nullptr, 1});
        log::info("order: {} runs to the player -- no package (RunOrder 4), running {}; combat stopped (in combat {} "
                  "-> {})",
                  NameAndId(helper), RunningOf(helper), was, helper->IsInCombat());
        return true;
    }
    if (std::ranges::find(g_refused, helper->GetFormID()) != g_refused.end())
        return false;
    Made *made = PackageFor(helper);
    if (!made)
    {
        g_refused.push_back(helper->GetFormID());
        return false;
    }
    auto *extra = helper->extraList.GetByType<RE::ExtraAliasInstanceArray>();
    if (!extra)
    {
        log::info("order: {} fills no alias -- no order", NameAndId(helper));
        g_refused.push_back(helper->GetFormID());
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
        log::info("order: {} has no alias package array ({}) -- no order", NameAndId(helper), arrays);
        g_refused.push_back(helper->GetFormID());
        return false;
    }
    made->condition->data.functionData.params[0] = helper;
    // RunOrder 3: out of the fight they are in, so that the package's
    // IgnoreCombat has nothing to give back to the combat AI.
    std::string stopped;
    if (StopsCombat())
    {
        const bool was = helper->IsInCombat();
        helper->StopCombat();
        stopped = fmt::format("; combat stopped (in combat {} -> {})", was, helper->IsInCombat());
    }
    helper->EvaluatePackage(true, false);
    g_standing.push_back({made->helperId, helper->GetHandle(), made->package, stopped.empty() ? 0 : 1});
    log::info("order: {} runs to the player -- package {:08X} first in {}; running {} before, {} now{}; arrays: {}",
              NameAndId(helper), made->package->GetFormID(), where,
              before ? fmt::format("{:08X}", before->GetFormID()) : std::string{"none"}, RunningOf(helper), stopped,
              arrays);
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

bool CoversOnTheWay(const RE::Actor *helper)
{
    return StopsCombat() && UnderRunOrder(helper);
}

void KeepOrderedOutOfCombat()
{
    if (g_standing.empty() || !StopsCombat())
        return;
    const auto now = std::chrono::steady_clock::now();
    for (Standing &standing : g_standing)
    {
        const auto helper = standing.helper.get();
        if (!helper || !helper->IsInCombat())
            continue;
        ++standing.combatStops;
        const auto target = helper->GetActorRuntimeData().currentCombatTarget.get();
        helper->StopCombat();
        // Every frame it may happen: said at most twice a second.
        if (now - standing.saidAt < std::chrono::milliseconds(500))
            continue;
        standing.saidAt = now;
        log::info("order: {} back in combat (target {}) -- stopped again, {} time(s) under this order; in combat now {}",
                  NameAndId(helper.get()), target ? NameAndId(target.get()) : std::string{"none"},
                  standing.combatStops, helper->IsInCombat());
    }
}

void EndAllRunOrders(const char *why)
{
    for (Standing &standing : g_standing)
        End(standing, why);
    g_standing.clear();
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
