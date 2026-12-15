#include "game/Settings.h"

#include "game/Log.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fhu::game
{

namespace
{

// Relative to the process, which the game runs from its own root; under MO2
// the virtual file system resolves it to whichever mod supplies the file,
// same as the .dll itself.
constexpr const char *kIniPath = "Data/SKSE/Plugins/FollowerHelpUp.ini";

Settings g_settings;

[[nodiscard]] log::Level LevelOf(std::string_view name) noexcept
{
    if (name == "debug")
        return log::Level::Debug;
    if (name == "warn")
        return log::Level::Warn;
    if (name == "error")
        return log::Level::Error;
    return log::Level::Info;
}

} // namespace

const Settings &CurrentSettings()
{
    return g_settings;
}

void LoadSettings()
{
    // Whatever the last file said, this one is announced: a level of "error"
    // must not hide the line that says the file was read at all.
    log::SetLevel(log::Level::Info);

    std::vector<std::string> notes;
    Settings fresh;
    std::ifstream file(kIniPath, std::ios::binary);
    if (file)
    {
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        fresh = ParseSettings(text, notes);
        log::info("settings: read {}", kIniPath);
    }
    else
    {
        log::info("settings: no {} -- running on the defaults", kIniPath);
    }
    for (const std::string &note : notes)
        log::warn("settings: {}", note);
    log::info("settings: the mod is {}, log level {}, default run distance {:.0f}, probe RunOrder {}",
              fresh.enabled ? "on" : "OFF (Enabled = false)", fresh.logLevel, fresh.defaultRunDistance,
              fresh.runOrder);

    g_settings = std::move(fresh);
    log::SetLevel(LevelOf(g_settings.logLevel));
}

bool SaveBalance(const Settings &balance)
{
    CopyBalance(g_settings, balance);

    std::string text;
    bool opened = false;
    if (std::ifstream file(kIniPath, std::ios::binary); file)
    {
        opened = true;
        text.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    }
    // There and not read whole (locked by another program, say): written
    // from what was read it would keep [Balance] alone and lose the rest of
    // the file. Missing altogether, [Balance] alone is all there is to keep.
    std::error_code missing;
    const auto size = std::filesystem::file_size(kIniPath, missing);
    if (!missing && (!opened || text.size() != size))
    {
        log::warn("settings: {} could not be read whole ({} of {} bytes) -- the menu's balance is NOT written, so "
                  "as not to lose the rest of it; it holds until a save is loaded",
                  kIniPath, opened ? text.size() : 0, size);
        return false;
    }
    const std::string fresh = WithBalance(text, g_settings);
    std::ofstream out(kIniPath, std::ios::binary | std::ios::trunc);
    if (out)
        out.write(fresh.data(), static_cast<std::streamsize>(fresh.size()));
    const bool wrote = out && out.flush();
    if (wrote)
        log::info("settings: the menu's balance written to {}", kIniPath);
    else
        log::warn("settings: the menu's balance could NOT be written to {} -- it holds until a save is loaded",
                  kIniPath);
    return wrote;
}

} // namespace fhu::game
