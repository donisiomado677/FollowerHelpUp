// The keys a help up can be given (core/Keys.h). No Skyrim.

#include <catch2/catch_test_macros.hpp>

#include "core/Keys.h"

#include <set>
#include <string>

using namespace fhu;

TEST_CASE("keys: the codes are the game's own", "[keys]")
{
    REQUIRE(KeyNamed("X") == 45);
    REQUIRE(KeyNamed("v") == 47);
    REQUIRE(KeyNamed("E") == 18);
    REQUIRE(KeyNamed("1") == 2);
    REQUIRE(KeyNamed("F12") == 88);
    REQUIRE(ButtonNamed("A") == 0x1000);
    REQUIRE(ButtonNamed("X") == 0x4000);
    REQUIRE(ButtonNamed("LT") == 9);
    REQUIRE(KeyNamed("nonsense") == -1);
    REQUIRE(ButtonNamed("") == -1);
}

TEST_CASE("keys: every name leads back to its code, and no name or code comes twice", "[keys]")
{
    const auto check = [](auto keys, auto named, auto name) {
        std::set<int> codes;
        std::set<std::string> names;
        for (const NamedKey &key : keys)
        {
            REQUIRE(named(key.name) == key.code);
            REQUIRE(name(key.code) == key.name);
            // In the ini a ; or # begins a comment.
            REQUIRE(std::string{key.name}.find_first_of(";#=") == std::string::npos);
            codes.insert(key.code);
            names.insert(std::string{key.name});
        }
        REQUIRE(codes.size() == keys.size());
        REQUIRE(names.size() == keys.size());
        REQUIRE(keys.front().code == 0); // "None" first, in the menu's list
    };
    check(Keys(), KeyNamed, KeyName);
    check(Buttons(), ButtonNamed, ButtonName);
    REQUIRE(KeyName(9999) == "?");
}
