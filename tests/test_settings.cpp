// FollowerHelpUp.ini: the text of the file into the numbers the mod runs on.

#include "core/Settings.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using fhu::ParseSettings;
using fhu::Settings;

namespace
{

[[nodiscard]] bool AnyNoteNames(const std::vector<std::string> &notes, std::string_view word)
{
    return std::ranges::any_of(notes, [&](const std::string &note) { return note.find(word) != std::string::npos; });
}

} // namespace

TEST_CASE("settings: an empty file gives the defaults")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("", notes);

    REQUIRE(notes.empty());
    REQUIRE(settings.enabled);
    REQUIRE(settings.logLevel == "info");
    REQUIRE(settings.defaultRunDistance == 1536.0f);
}

TEST_CASE("settings: values are read by section and key")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("[General]\n"
                                            "Enabled = false\n"
                                            "LogLevel = debug\n"
                                            "[HelpUp]\n"
                                            "DefaultRunDistance = 600 ; a short leash\n",
                                            notes);

    REQUIRE(notes.empty());
    REQUIRE_FALSE(settings.enabled);
    REQUIRE(settings.logLevel == "debug");
    REQUIRE(settings.defaultRunDistance == 600.0f);
}

TEST_CASE("settings: a run distance of zero is allowed -- nobody helps unless the menu says so")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("[HelpUp]\nDefaultRunDistance = 0\n", notes);

    REQUIRE(notes.empty());
    REQUIRE(settings.defaultRunDistance == 0.0f);
}

TEST_CASE("settings: a run distance that makes no sense leaves the default and says so")
{
    for (const char *bad : {"-5", "4000", "abc", ""})
    {
        std::vector<std::string> notes;
        const Settings settings =
            ParseSettings(std::string("[HelpUp]\nDefaultRunDistance = ") + bad + "\n", notes);

        CAPTURE(bad);
        REQUIRE(settings.defaultRunDistance == 1536.0f);
        REQUIRE(notes.size() == 1);
        REQUIRE(AnyNoteNames(notes, "DefaultRunDistance"));
    }
}

TEST_CASE("settings: an unknown key, an unknown section and a stray line are each noted, and nothing fails")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("Stray = 1\n"
                                            "[General]\n"
                                            "Speed = 3\n"
                                            "just words\n"
                                            "[Potions]\n"
                                            "Give = true\n"
                                            "[HelpUp]\n"
                                            "DefaultRunDistance = 800\n",
                                            notes);

    REQUIRE(settings.defaultRunDistance == 800.0f);
    REQUIRE(notes.size() == 4);
    REQUIRE(AnyNoteNames(notes, "Stray"));
    REQUIRE(AnyNoteNames(notes, "Speed"));
    REQUIRE(AnyNoteNames(notes, "just words"));
    REQUIRE(AnyNoteNames(notes, "Potions"));
}

TEST_CASE("settings: a log level nobody knows leaves info and says so")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("[General]\nLogLevel = loud\n", notes);

    REQUIRE(settings.logLevel == "info");
    REQUIRE(notes.size() == 1);
}

TEST_CASE("settings: a file saved with a byte-order mark and Windows line ends reads the same")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("\xEF\xBB\xBF[HelpUp]\r\nDefaultRunDistance = 1024\r\n", notes);

    REQUIRE(notes.empty());
    REQUIRE(settings.defaultRunDistance == 1024.0f);
}

// The file a player installs says what the code does when there is no file.
TEST_CASE("settings: the shipped ini is the defaults, with no notes")
{
    std::ifstream file(FHU_ASSETS_DIR "/FollowerHelpUp.ini", std::ios::binary);
    REQUIRE(file);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    std::vector<std::string> notes;
    const Settings settings = ParseSettings(text, notes);

    REQUIRE(notes.empty());
    REQUIRE(settings == Settings{});
}

TEST_CASE("settings: the balance of a raise is read from [Balance]")
{
    std::vector<std::string> notes;
    const Settings defaults = ParseSettings("", notes);
    REQUIRE(defaults.holdSeconds == 3.0);
    REQUIRE(defaults.raiseHealthPercent == 30.0f);
    REQUIRE(defaults.staminaCostPercent == 30.0f);
    REQUIRE(defaults.coverPercent == 50.0f);
    REQUIRE(defaults.retreatHealthPercent == 25.0f);
    REQUIRE(defaults.restSeconds == 5.0);
    REQUIRE(defaults.oncePerFight);

    const Settings settings = ParseSettings("[Balance]\n"
                                            "HoldSeconds = 4.5\n"
                                            "RaiseHealthPercent = 50\n"
                                            "StaminaCostPercent = 0\n"
                                            "CoverPercent = 75\n"
                                            "RetreatHealthPercent = 10\n"
                                            "RestSeconds = 2\n"
                                            "OncePerFight = false\n",
                                            notes);
    REQUIRE(notes.empty());
    REQUIRE(settings.holdSeconds == 4.5);
    REQUIRE(settings.raiseHealthPercent == 50.0f);
    REQUIRE(settings.staminaCostPercent == 0.0f);
    REQUIRE(settings.coverPercent == 75.0f);
    REQUIRE(settings.retreatHealthPercent == 10.0f);
    REQUIRE(settings.restSeconds == 2.0);
    REQUIRE_FALSE(settings.oncePerFight);
}

TEST_CASE("settings: a balance number out of range is brought to the nearest end, with a note")
{
    std::vector<std::string> notes;
    const Settings settings = ParseSettings("[Balance]\n"
                                            "HoldSeconds = 0\n"
                                            "RaiseHealthPercent = 500\n"
                                            "CoverPercent = -20\n"
                                            "RestSeconds = abc\n",
                                            notes);
    REQUIRE(settings.holdSeconds == 0.5);
    REQUIRE(settings.raiseHealthPercent == 90.0f);
    REQUIRE(settings.coverPercent == 0.0f);
    // Not a number at all: the default stands.
    REQUIRE(settings.restSeconds == 5.0);
    REQUIRE(notes.size() == 4);
    REQUIRE(AnyNoteNames(notes, "HoldSeconds"));
    REQUIRE(AnyNoteNames(notes, "RaiseHealthPercent"));
    REQUIRE(AnyNoteNames(notes, "CoverPercent"));
    REQUIRE(AnyNoteNames(notes, "RestSeconds"));
}

namespace
{

std::string ShippedIni()
{
    std::ifstream file(FHU_ASSETS_DIR "/FollowerHelpUp.ini", std::ios::binary);
    REQUIRE(file);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

// A balance with every number off its default.
Settings OtherBalance()
{
    Settings s;
    s.holdSeconds = 4.5;
    s.raiseHealthPercent = 50.0f;
    s.staminaCostPercent = 0.0f;
    s.coverPercent = 75.0f;
    s.retreatHealthPercent = 10.0f;
    s.restSeconds = 2.0;
    s.oncePerFight = false;
    s.fallWaitSeconds = 35.0;
    return s;
}

} // namespace

TEST_CASE("settings: how long the fallen player waits is read from [Balance], and held to its range")
{
    std::vector<std::string> notes;
    REQUIRE(ParseSettings("", notes).fallWaitSeconds == 20.0);
    REQUIRE(ParseSettings("[Balance]\nFallWaitSeconds = 35\n", notes).fallWaitSeconds == 35.0);
    REQUIRE(notes.empty());
    REQUIRE(ParseSettings("[Balance]\nFallWaitSeconds = 1\n", notes).fallWaitSeconds == 5.0);
    REQUIRE(ParseSettings("[Balance]\nFallWaitSeconds = 500\n", notes).fallWaitSeconds == 60.0);
    REQUIRE(notes.size() == 2);
}

TEST_CASE("settings: the menu's balance written into the shipped ini reads back, and nothing else moves")
{
    const std::string shipped = ShippedIni();
    // The defaults written into the file as shipped change not a byte.
    REQUIRE(WithBalance(shipped, Settings{}) == shipped);

    const std::string written = WithBalance(shipped, OtherBalance());
    std::vector<std::string> notes;
    const Settings read = ParseSettings(written, notes);
    REQUIRE(notes.empty());
    REQUIRE(read == OtherBalance());
    // The comments stay, and so does what is not balance.
    REQUIRE(written.find("; The numbers of a raise.") != std::string::npos);
    REQUIRE(written.find("DefaultRunDistance = 1536") != std::string::npos);
    REQUIRE(written.find("HoldSeconds = 4.5") != std::string::npos);
    REQUIRE(written.find("OncePerFight = false") != std::string::npos);
}

TEST_CASE("settings: only the balance is written -- the rest of the file keeps what its text says")
{
    Settings other = OtherBalance();
    other.enabled = false;
    other.defaultRunDistance = 512.0f;
    const std::string written = WithBalance("[General]\nEnabled = true\n[HelpUp]\nDefaultRunDistance = 1024\n", other);
    std::vector<std::string> notes;
    const Settings read = ParseSettings(written, notes);
    REQUIRE(read.enabled);
    REQUIRE(read.defaultRunDistance == 1024.0f);
    REQUIRE(read.holdSeconds == 4.5);
}

TEST_CASE("settings: a key the file lacks is added to [Balance]; a file without the section gains it", "[settings]")
{
    std::vector<std::string> notes;
    // An ini of 0.2.0 has no FallWaitSeconds; a section follows [Balance].
    const std::string old = "[Balance]\nHoldSeconds = 3\n\n[General]\nEnabled = true\n";
    const std::string written = WithBalance(old, OtherBalance());
    REQUIRE(ParseSettings(written, notes) == OtherBalance());
    REQUIRE(notes.empty());
    REQUIRE(written.find("FallWaitSeconds = 35") < written.find("[General]"));

    REQUIRE(ParseSettings(WithBalance("", OtherBalance()), notes) == OtherBalance());
    REQUIRE(ParseSettings(WithBalance("[General]\nLogLevel = debug", OtherBalance()), notes).logLevel == "debug");
    REQUIRE(ParseSettings(WithBalance("[General]\nLogLevel = debug", OtherBalance()), notes).restSeconds == 2.0);
    REQUIRE(notes.empty());
}

TEST_CASE("settings: writing keeps Windows line ends, a byte-order mark, a comment after a value, and any spelling")
{
    const std::string text = "\xEF\xBB\xBF[balance]\r\n  holdseconds=3   ; mine\r\nRestSeconds = 5\r\n";
    const std::string written = WithBalance(text, OtherBalance());
    REQUIRE(written.starts_with("\xEF\xBB\xBF[balance]\r\n  holdseconds= 4.5 ; mine\r\nRestSeconds = 2\r\n"));
    // Every line it added ends as the file's lines do.
    REQUIRE(written.find("\r\n") != std::string::npos);
    for (std::size_t at = written.find('\n'); at != std::string::npos; at = written.find('\n', at + 1))
        REQUIRE(written[at - 1] == '\r');
    std::vector<std::string> notes;
    REQUIRE(ParseSettings(written, notes).holdSeconds == 4.5);
    REQUIRE(notes.empty());
}

TEST_CASE("settings: copying the balance takes all of [Balance] and nothing else")
{
    Settings to;
    to.enabled = false;
    to.logLevel = "debug";
    to.defaultRunDistance = 512.0f;
    CopyBalance(to, OtherBalance());
    Settings expected = OtherBalance();
    expected.enabled = false;
    expected.logLevel = "debug";
    expected.defaultRunDistance = 512.0f;
    REQUIRE(to == expected);
}

TEST_CASE("settings: the probe's run order is read from [Probe] -- 0 to 5 and the hybrid by default")
{
    std::vector<std::string> notes;
    REQUIRE(ParseSettings("", notes).runOrder == 5);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 0\n", notes).runOrder == 0);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 1\n", notes).runOrder == 1);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 2\n", notes).runOrder == 2);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 3\n", notes).runOrder == 3);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 4\n", notes).runOrder == 4);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 5\n", notes).runOrder == 5);
    REQUIRE(notes.empty());
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 6\n", notes).runOrder == 5);
    REQUIRE(ParseSettings("[Probe]\nRunOrder = 0.5\n", notes).runOrder == 5);
    REQUIRE(notes.size() == 2);
    REQUIRE(AnyNoteNames(notes, "RunOrder"));
}

TEST_CASE("settings: the hybrid's ring is read from [Probe] -- the reach to 2000 units")
{
    std::vector<std::string> notes;
    REQUIRE(ParseSettings("", notes).hybridRing == fhu::kHybridRingDefault);
    REQUIRE(ParseSettings("[Probe]\nHybridRing = 200\n", notes).hybridRing == 200.0f);
    REQUIRE(ParseSettings("[Probe]\nHybridRing = 650\n", notes).hybridRing == 650.0f);
    REQUIRE(ParseSettings("[Probe]\nHybridRing = 2000\n", notes).hybridRing == 2000.0f);
    REQUIRE(notes.empty());
    REQUIRE(ParseSettings("[Probe]\nHybridRing = 150\n", notes).hybridRing == fhu::kHybridRingDefault);
    REQUIRE(ParseSettings("[Probe]\nHybridRing = far\n", notes).hybridRing == fhu::kHybridRingDefault);
    REQUIRE(notes.size() == 2);
    REQUIRE(AnyNoteNames(notes, "HybridRing"));
    // Not the menu's to set.
    REQUIRE(ParseBalanceOver(Settings{}, "[Probe]\nHybridRing = 900\n", notes).hybridRing == fhu::kHybridRingDefault);
}

TEST_CASE("settings: the stability-14 probe ShieldRun is 0 or 1, off by default")
{
    std::vector<std::string> notes;
    REQUIRE(ParseSettings("", notes).shieldRun == 0);
    const Settings on = ParseSettings("[Probe]\nShieldRun = 1\n", notes);
    REQUIRE(on.shieldRun == 1);
    REQUIRE(on.runOrder == 5);
    REQUIRE(notes.empty());
    REQUIRE(ParseSettings("[Probe]\nShieldRun = yes\n", notes).shieldRun == 0);
    REQUIRE(notes.size() == 1);
    REQUIRE(AnyNoteNames(notes, "ShieldRun"));
}

TEST_CASE("settings: the menu's balance file cannot turn the stability-14 probe on")
{
    std::vector<std::string> notes;
    const Settings over = ParseBalanceOver(Settings{}, "[Probe]\nShieldRun = 1\n", notes);
    REQUIRE(over.shieldRun == 0);
}

// The menu's balance lives in a file of its own, read over the shipped one:
// an update that replaces FollowerHelpUp.ini does not take it away.
TEST_CASE("settings: a second file read over the first changes only what it says")
{
    std::vector<std::string> notes;
    const Settings base =
        ParseSettings("[Balance]\nHoldSeconds = 2\nCoverPercent = 80\n[Probe]\nRunOrder = 1\n", notes);
    const Settings over = ParseSettingsOver(base, "[Balance]\nCoverPercent = 100\nOncePerFight = false\n", notes);
    REQUIRE(notes.empty());
    REQUIRE(over.coverPercent == 100.0f);
    REQUIRE(!over.oncePerFight);
    REQUIRE(over.holdSeconds == 2.0);
    REQUIRE(over.runOrder == 1);
    REQUIRE(ParseSettingsOver(base, "", notes) == base);
}

TEST_CASE("settings: the balance file gives the balance alone")
{
    std::vector<std::string> notes;
    const Settings base = ParseSettings("[Balance]\nHoldSeconds = 2\n[Probe]\nRunOrder = 3\n", notes);
    const Settings over = ParseBalanceOver(
        base, "[General]\nEnabled = false\n[Balance]\nHoldSeconds = 4\nFallWaitSeconds = 45\n[Probe]\nRunOrder = 1\n",
        notes);
    REQUIRE(over.holdSeconds == 4.0);
    REQUIRE(over.fallWaitSeconds == 45.0);
    REQUIRE(over.enabled == base.enabled);
    REQUIRE(over.runOrder == 3);
}

TEST_CASE("settings: every value the menu writes comes back from the balance file")
{
    std::vector<std::string> notes;
    Settings menu;
    menu.holdSeconds = 4.0;
    menu.raiseHealthPercent = 90.0f;
    menu.staminaCostPercent = 1.0f;
    menu.coverPercent = 100.0f;
    menu.retreatHealthPercent = 1.0f;
    menu.restSeconds = 2.0;
    menu.oncePerFight = false;
    menu.fallWaitSeconds = 60.0;
    const Settings back = ParseBalanceOver(Settings{}, WithBalance("", menu), notes);
    REQUIRE(notes.empty());
    Settings expected;
    CopyBalance(expected, menu);
    REQUIRE(back == expected);
}

TEST_CASE("settings: a value the second file gets wrong leaves the first file's, with a note")
{
    std::vector<std::string> notes;
    const Settings base = ParseSettings("[Balance]\nHoldSeconds = 2\n", notes);
    const Settings over = ParseSettingsOver(base, "[Balance]\nHoldSeconds = soon\n", notes);
    REQUIRE(over.holdSeconds == 2.0);
    REQUIRE(notes.size() == 1);
    REQUIRE(AnyNoteNames(notes, "HoldSeconds"));
}
