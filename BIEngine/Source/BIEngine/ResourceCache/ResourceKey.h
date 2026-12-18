#pragma once

#include <cctype>
#include "../StdLib/Algorithm.h"
#include "../StdLib/String.h"

namespace BIEngine {

inline String ResourceKey(String name)
{
   Replace(name.Begin(), name.End(), '\\', '/');
   Transform(name.Begin(), name.End(), name.Begin(), [](uint8_t c) { return std::tolower(c); });
   return name;
}

} // namespace BIEngine
