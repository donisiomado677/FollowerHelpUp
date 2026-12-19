#pragma once
// The keys and gamepad buttons a help up can be given: the game's own codes
// (DirectInput's for the keyboard, the game's masks for the gamepad) and the
// names the ini, the menu and the ring show for them. No Skyrim.

#include <algorithm>
#include <span>
#include <string_view>

namespace fhu
{

struct NamedKey
{
    int code;
    std::string_view name;
};

namespace keys
{
inline constexpr NamedKey kKeyboard[] = {
    {0, "None"},        {30, "A"},          {48, "B"},           {46, "C"},          {32, "D"},
    {18, "E"},          {33, "F"},          {34, "G"},           {35, "H"},          {23, "I"},
    {36, "J"},          {37, "K"},          {38, "L"},           {50, "M"},          {49, "N"},
    {24, "O"},          {25, "P"},          {16, "Q"},           {19, "R"},          {31, "S"},
    {20, "T"},          {22, "U"},          {47, "V"},           {17, "W"},          {45, "X"},
    {21, "Y"},          {44, "Z"},          {2, "1"},            {3, "2"},           {4, "3"},
    {5, "4"},           {6, "5"},           {7, "6"},            {8, "7"},           {9, "8"},
    {10, "9"},          {11, "0"},          {59, "F1"},          {60, "F2"},         {61, "F3"},
    {62, "F4"},         {63, "F5"},         {64, "F6"},          {65, "F7"},         {66, "F8"},
    {67, "F9"},         {68, "F10"},        {87, "F11"},         {88, "F12"},        {57, "Space"},
    {28, "Enter"},      {15, "Tab"},        {14, "Backspace"},   {58, "Caps Lock"},  {42, "Left Shift"},
    {54, "Right Shift"},{29, "Left Ctrl"},  {157, "Right Ctrl"}, {56, "Left Alt"},   {184, "Right Alt"},
    {200, "Up"},        {208, "Down"},      {203, "Left"},       {205, "Right"},     {210, "Insert"},
    {211, "Delete"},    {199, "Home"},      {207, "End"},        {201, "Page Up"},   {209, "Page Down"},
    {82, "Num 0"},      {79, "Num 1"},      {80, "Num 2"},       {81, "Num 3"},      {75, "Num 4"},
    {76, "Num 5"},      {77, "Num 6"},      {71, "Num 7"},       {72, "Num 8"},      {73, "Num 9"},
    {83, "Num Dot"},    {55, "Num Star"},   {74, "Num Minus"},   {78, "Num Plus"},   {181, "Num Slash"},
    {156, "Num Enter"}, {41, "Tilde"},      {12, "Minus"},       {13, "Equals"},     {26, "Left Bracket"},
    {27, "Right Bracket"}, {39, "Semicolon"}, {40, "Quote"},     {51, "Comma"},      {52, "Period"},
    {53, "Slash"},      {43, "Backslash"},
};
inline constexpr NamedKey kGamepad[] = {
    {0, "None"},        {0x1000, "A"},  {0x2000, "B"},   {0x4000, "X"},    {0x8000, "Y"},   {0x0100, "LB"},
    {0x0200, "RB"},     {9, "LT"},      {10, "RT"},      {0x0040, "LS"},   {0x0080, "RS"},  {0x0001, "Pad Up"},
    {0x0002, "Pad Down"}, {0x0004, "Pad Left"}, {0x0008, "Pad Right"}, {0x0020, "Back"},   {0x0010, "Start"},
};

constexpr char Lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

constexpr int CodeOf(std::span<const NamedKey> list, std::string_view name) noexcept
{
    for (const NamedKey &key : list)
        if (std::ranges::equal(key.name, name, [](char a, char b) { return Lower(a) == Lower(b); }))
            return key.code;
    return -1;
}

constexpr std::string_view NameOf(std::span<const NamedKey> list, int code) noexcept
{
    for (const NamedKey &key : list)
        if (key.code == code)
            return key.name;
    return "?";
}
} // namespace keys

// Every one there is, "None" (0) first.
constexpr std::span<const NamedKey> Keys() noexcept { return keys::kKeyboard; }
constexpr std::span<const NamedKey> Buttons() noexcept { return keys::kGamepad; }

// The code of a name, in any case of letters; -1 for a name nobody knows.
constexpr int KeyNamed(std::string_view name) noexcept { return keys::CodeOf(keys::kKeyboard, name); }
constexpr int ButtonNamed(std::string_view name) noexcept { return keys::CodeOf(keys::kGamepad, name); }

constexpr std::string_view KeyName(int code) noexcept { return keys::NameOf(keys::kKeyboard, code); }
constexpr std::string_view ButtonName(int code) noexcept { return keys::NameOf(keys::kGamepad, code); }

} // namespace fhu
