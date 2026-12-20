#include "game/Partners.h"

#include "game/Log.h"
#include "game/Party.h"
#include "game/Tick.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string_view>
#include <system_error>
#include <utility>

namespace fhu::game
{
namespace
{

// The names of the API: never to change once released.
constexpr const char *kDown = "FHU_Down";
constexpr const char *kUp = "FHU_Up";
constexpr const char *kLost = "FHU_Lost";
constexpr const char *kHelp = "FHU_Help";
constexpr const char *kRaise = "FHU_Raise";

// From the game's folder, as the animation's files are looked for.
constexpr const char *kFolder = "Data/SKSE/Plugins/FollowerHelpUp/Partners";

std::vector<std::string> g_mods; // settled in InstallPartners

struct Word
{
    const char *event;
    std::uint32_t id;
    std::string mod;
    float number;
};

std::mutex g_lock; // over the three below
PartnerFalls g_falls;
std::vector<Word> g_words; // to go out
double g_steppedAt{-1.0};

std::atomic<bool> g_noActorSaid{false};
std::atomic<bool> g_noFileSaid{false};

class PartnerEvents final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
{
  public:
    RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent *event,
                                          RE::BSTEventSource<SKSE::ModCallbackEvent> *) override
    {
        const char *raw = event ? event->eventName.c_str() : nullptr;
        const std::string_view name = raw ? raw : "";
        const bool down = SameName(name, kDown);
        const bool up = SameName(name, kUp);
        if (!down && !up && !SameName(name, kLost))
            return RE::BSEventNotifyControl::kContinue;

        const char *said = event->strArg.c_str();
        const std::string_view mod = said ? said : "";
        auto *actor = event->sender ? event->sender->As<RE::Actor>() : nullptr;
        if (!actor)
        {
            if (!g_noActorSaid.exchange(true))
                log::warn("partner: {} from \"{}\" with no actor as its sender -- it must be sent from the fallen "
                          "actor (akActor.SendModEvent); not taken",
                          name, mod);
            return RE::BSEventNotifyControl::kContinue;
        }
        const std::uint32_t id = actor->GetFormID();
        if (down)
            HearDown(actor, id, mod, event->numArg);
        else
            HearEnd(actor, id, mod, up);
        return RE::BSEventNotifyControl::kContinue;
    }

  private:
    static void HearDown(RE::Actor *actor, std::uint32_t id, std::string_view mod, float seconds)
    {
        PartnerFalls::Heard heard;
        {
            const std::scoped_lock lock(g_lock);
            heard = g_falls.Down(id, mod, seconds);
        }
        if (heard == PartnerFalls::Heard::Again)
            return;
        log::info("partner: {} is down, says \"{}\" ({:.1f} s){}", NameAndId(actor), mod, seconds,
                  heard == PartnerFalls::Heard::TakenOver ? " -- taken over from another mod" : "");
        if (g_mods.empty() && !g_noFileSaid.exchange(true))
            log::warn("partner: \"{}\" has no file in {} -- helped all the same, but Fall instead of dying does not "
                      "make way for it, and the menu does not name it",
                      mod, kFolder);
        RouseTick();
    }

    static void HearEnd(RE::Actor *actor, std::uint32_t id, std::string_view mod, bool up)
    {
        std::string holder;
        bool taken = false;
        {
            const std::scoped_lock lock(g_lock);
            if (const PartnerFall *fall = g_falls.Of(id))
                holder = fall->mod;
            taken = up ? g_falls.Up(id, mod) : g_falls.Lost(id, mod);
        }
        if (taken)
            log::info("partner: {} {}, says \"{}\"", NameAndId(actor), up ? "is up" : "is lost to us", mod);
        else
            log::info("partner: \"{}\" says that {} {}, but {} -- not taken", mod, NameAndId(actor),
                      up ? "is up" : "is lost",
                      holder.empty() ? std::string{"is not down by anyone's word"}
                                     : fmt::format("\"{}\" has them", holder));
    }
};
PartnerEvents g_events;

} // namespace

void InstallPartners()
{
    std::error_code error;
    for (std::filesystem::directory_iterator at{kFolder, error}, end; !error && at != end; at.increment(error))
        if (_wcsicmp(at->path().extension().c_str(), L".txt") == 0)
        {
            const std::u8string stem = at->path().stem().u8string();
            g_mods.emplace_back(stem.begin(), stem.end());
        }
    std::ranges::sort(g_mods);
    auto *source = SKSE::GetModCallbackEventSource();
    if (source)
        source->AddEventSink(&g_events);
    std::string names;
    for (const std::string &mod : g_mods)
        names += fmt::format("{}\"{}\"", names.empty() ? "" : ", ", mod);
    log::info("partner: {} other mods' falls; by their files: {}",
              source ? "listening for" : "NO mod events from SKSE, deaf to", names.empty() ? "none" : names);
}

const std::vector<std::string> &PartnerMods() noexcept
{
    return g_mods;
}

bool AnyPartnerMod() noexcept
{
    return !g_mods.empty();
}

bool PartnerHolds(RE::Actor *actor)
{
    if (!actor)
        return false;
    const std::scoped_lock lock(g_lock);
    return g_falls.Of(actor->GetFormID()) != nullptr;
}

bool AnyPartnerFall()
{
    const std::scoped_lock lock(g_lock);
    return !g_falls.Empty();
}

bool PartnerAsked(std::uint32_t id)
{
    const std::scoped_lock lock(g_lock);
    const PartnerFall *fall = g_falls.Of(id);
    return fall && fall->asked;
}

bool PartnerSaidUp(std::uint32_t id)
{
    const std::scoped_lock lock(g_lock);
    return g_falls.SaidUp(id);
}

std::string PartnerOf(std::uint32_t id)
{
    const std::scoped_lock lock(g_lock);
    const PartnerFall *fall = g_falls.Of(id);
    return fall ? fall->mod : std::string{};
}

bool AskPartner(RE::Actor *actor, float healthShare)
{
    if (!actor)
        return false;
    const std::uint32_t id = actor->GetFormID();
    const std::scoped_lock lock(g_lock);
    const PartnerFall *fall = g_falls.Of(id);
    if (!fall)
        return false;
    // Noted before it goes out: the answer may come inside the sending.
    g_words.push_back({kRaise, id, fall->mod, healthShare});
    g_falls.Asked(id);
    return true;
}

void StepPartners(double now, const std::function<bool(std::uint32_t)> &helped)
{
    std::vector<std::uint32_t> ids;
    {
        const std::scoped_lock lock(g_lock);
        if (g_falls.Empty())
        {
            g_steppedAt = -1.0;
            return;
        }
        ids = g_falls.Ids();
    }
    std::erase_if(ids, [](std::uint32_t id) {
        auto *actor = RE::TESForm::LookupByID<RE::Actor>(id);
        return actor && !actor->IsDead();
    });
    std::vector<PartnerFall> silent;
    {
        const std::scoped_lock lock(g_lock);
        for (const std::uint32_t id : ids)
            g_falls.Forget(id);
        const double seconds = g_steppedAt < 0.0 ? 0.0 : (std::max)(0.0, now - g_steppedAt);
        g_steppedAt = now;
        silent = g_falls.Step(seconds, helped);
    }
    for (const std::uint32_t id : ids)
        log::info("partner: {:08X} is dead or gone -- no longer down by anyone's word", id);
    for (const PartnerFall &fall : silent)
        log::warn("partner: \"{}\" {} -- {:08X} is taken as up until it says \"down\" again", fall.mod,
                  fall.asked ? "was asked to raise and said nothing in 10 s" : "said nothing more within its time",
                  fall.id);
}

void TellPartners(const std::function<HelpState(std::uint32_t)> &stateOf)
{
    std::vector<std::uint32_t> ids;
    {
        const std::scoped_lock lock(g_lock);
        ids = g_falls.Ids();
    }
    for (const std::uint32_t id : ids)
    {
        const HelpState state = stateOf(id);
        std::string mod;
        {
            const std::scoped_lock lock(g_lock);
            if (!g_falls.Tell(id, state))
                continue;
            mod = g_falls.Of(id)->mod;
            g_words.push_back({kHelp, id, mod, static_cast<float>(state)});
        }
        log::info("partner: \"{}\" told of {:08X}: {}", mod, id,
                  state == HelpState::By         ? "a helper is by them"
                  : state == HelpState::OnTheWay ? "a helper is on the way"
                                                 : "nobody is helping");
    }
}

void FlushPartnerEvents()
{
    std::vector<Word> words;
    {
        const std::scoped_lock lock(g_lock);
        if (g_words.empty())
            return;
        words.swap(g_words);
    }
    auto *source = SKSE::GetModCallbackEventSource();
    if (!source)
        return;
    for (const Word &word : words)
        if (auto *actor = RE::TESForm::LookupByID<RE::Actor>(word.id))
        {
            SKSE::ModCallbackEvent event{word.event, word.mod, word.number, actor};
            source->SendEvent(&event);
        }
}

void ForgetPartners()
{
    const std::scoped_lock lock(g_lock);
    g_falls.Clear();
    g_words.clear();
    g_steppedAt = -1.0;
}

} // namespace fhu::game
