#pragma once
// What the mod calls itself: in the log's first line, in the menu.

#include <string_view>

namespace fhu
{

inline constexpr std::string_view kModName = "Follower Help Up";

// "0.3.5": the project's version, as CMake hands it to this library.
[[nodiscard]] std::string_view Version() noexcept;

} // namespace fhu
