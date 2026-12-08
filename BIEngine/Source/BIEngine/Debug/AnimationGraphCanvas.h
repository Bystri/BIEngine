#pragma once

#include <imgui.h>
#include <tinyxml2.h>
#include <optional>
#include <cstdint>

namespace BIEngine {

bool DrawAnimationGraphCanvas(tinyxml2::XMLElement* root, ImVec2& pan, tinyxml2::XMLElement*& selected,
   std::optional<uint32_t> activeState, const tinyxml2::XMLElement* snapshot = nullptr);

} // namespace BIEngine
