#include "AnimationGraphCanvas.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <string>

namespace BIEngine {
using tinyxml2::XMLElement;

namespace {
constexpr float NodeWidth = 142.0f;
constexpr float NodeHeight = 50.0f;
constexpr float Margin = 18.0f;
constexpr float ColumnSpacing = 195.0f;
constexpr float RowSpacing = 95.0f;
constexpr int32_t Columns = 3;

constexpr ImU32 EdgeColor = IM_COL32(147, 161, 181, 255);
constexpr ImU32 SelectedColor = IM_COL32(244, 179, 84, 255);
constexpr ImU32 ActiveColor = IM_COL32(90, 214, 144, 255);

const char* Attr(const XMLElement* item, const char* key)
{
   const auto* value = item->Attribute(key);
   return value ? value : "";
}

std::string StateLabel(const XMLElement* s)
{
   return std::string(Attr(s, "id")) + "  " + Attr(s, "name");
}

}

bool DrawAnimationGraphCanvas(XMLElement* root, ImVec2& pan, XMLElement*& selected,
   std::optional<uint32_t> activeState, const XMLElement* snapshot)
{
   bool moved = false;
   const auto* last = snapshot ? snapshot->FirstChildElement("LastTransition") : nullptr;
   const bool blending = last && last->BoolAttribute("blending");
   ImGui::BeginChild("canvas", {}, true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
   auto* draw = ImGui::GetWindowDrawList();
   auto origin = ImGui::GetCursorScreenPos();
   if (ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
      auto delta = ImGui::GetIO().MouseDelta;
      pan.x += delta.x;
      pan.y += delta.y;
   }
   origin.x += pan.x + Margin;
   origin.y += pan.y + Margin;
   std::map<std::string, ImVec2> positions;
   const auto mouse = ImGui::GetMousePos();
   const bool pickEdge = ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
   positions["*"] = origin;
   int32_t index = 0;
   for (auto* s = root->FirstChildElement("State"); s; s = s->NextSiblingElement("State"), ++index) {
      positions[Attr(s, "id")] = {origin.x + s->FloatAttribute("editorX", (index % Columns) * ColumnSpacing),
         origin.y + s->FloatAttribute("editorY", (1 + index / Columns) * RowSpacing)};
   }
   for (auto* t = root->FirstChildElement("Transition"); t; t = t->NextSiblingElement("Transition")) {
      auto from = positions.find(Attr(t, "from")), to = positions.find(Attr(t, "to"));
      if (from == positions.end() || to == positions.end()) {
         continue;
      }
      const auto a = from->second, b = to->second;
      const bool transitioning = blending && last->UnsignedAttribute("id") == t->UnsignedAttribute("id");
      const auto color = transitioning ? ActiveColor : (selected == t ? SelectedColor : EdgeColor);
      constexpr float Arrow = 6.0f;
      if (from == to) {
         ImVec2 start{a.x + NodeWidth * 0.7f, a.y}, end{a.x + NodeWidth * 0.3f, a.y};
         draw->AddBezierCubic(start, {start.x, start.y - NodeHeight}, {end.x, end.y - NodeHeight}, end, color, 2);
         draw->AddTriangleFilled(end, {end.x - Arrow, end.y - Arrow}, {end.x + Arrow, end.y - Arrow}, color);
         if (pickEdge && mouse.x >= end.x && mouse.x <= start.x && mouse.y < start.y && mouse.y > start.y - NodeHeight) {
            selected = t;
         }
      } else {
         float dx = b.x - a.x, dy = b.y - a.y;
         const float length = std::hypot(dx, dy);
         if (length < 1.0f) {
            continue;
         }
         dx /= length;
         dy /= length;
         ImVec2 start{a.x + NodeWidth / 2 - dy * Arrow, a.y + NodeHeight / 2 + dx * Arrow};
         ImVec2 end{start.x + (b.x-a.x), start.y + (b.y-a.y)};
         draw->AddLine(start, end, color, 2);
         const float along = (mouse.x - start.x) * dx + (mouse.y - start.y) * dy;
         const float distance = std::abs((mouse.x - start.x) * dy - (mouse.y - start.y) * dx);
         if (pickEdge && along >= 0 && along <= length && distance < Arrow) {
            selected = t;
         }
         ImVec2 tip{(start.x + end.x)/2, (start.y + end.y)/2};
         draw->AddTriangleFilled(tip, {tip.x - dx*Arrow*2 - dy*Arrow, tip.y - dy*Arrow*2 + dx*Arrow},
            {tip.x - dx*Arrow*2 + dy*Arrow, tip.y - dy*Arrow*2 - dx*Arrow}, color);
      }
   }
   draw->AddRectFilled(origin, {origin.x + NodeWidth, origin.y + NodeHeight}, IM_COL32(64, 64, 75, 255), 5);
   draw->AddText({origin.x + 8, origin.y + 8}, IM_COL32_WHITE, "*  Any state");
   for (auto* s = root->FirstChildElement("State"); s; s = s->NextSiblingElement("State")) {
      const auto pos = positions[Attr(s, "id")];
      ImVec2 end{pos.x + NodeWidth, pos.y + NodeHeight};
      const auto id = s->UnsignedAttribute("id");
      const bool current = activeState && *activeState == id;
      const bool source = blending && last->UnsignedAttribute("from") == id;
      const bool active = current || source;
      draw->AddRectFilled(pos, end, IM_COL32(49, 61, 76, 255), 5);
      draw->AddRect(pos, end, active ? ActiveColor : (s == selected ? SelectedColor : EdgeColor), 5, 0, 2);
      draw->PushClipRect(pos, end, true);
      auto title = StateLabel(s);
      if (root->Attribute("initial", Attr(s, "id"))) {
         title = "> " + title;
      }
      draw->AddText({pos.x + 6, pos.y + 4}, IM_COL32_WHITE, title.c_str());
      std::string caption = Attr(s, "clip");
      if (snapshot && active) {
         char weights[64];
         const float weight = snapshot->FloatAttribute("weight");
         if (current && source) {
            std::snprintf(weights, sizeof(weights), "%.0f%% / %.0f%% ", (1-weight)*100, weight*100);
         } else {
            std::snprintf(weights, sizeof(weights), "%.0f%% ", (current ? weight : 1-weight)*100);
         }
         if (source && last->BoolAttribute("frozen")) {
            caption = "frozen mix";
         }
         caption.insert(0, weights);
      }
      draw->AddText({pos.x + 6, pos.y + NodeHeight/2}, EdgeColor, caption.c_str());
      draw->PopClipRect();
      ImGui::SetCursorScreenPos(pos);
      ImGui::PushID(s);
      ImGui::InvisibleButton("state", {NodeWidth, NodeHeight});
      if (ImGui::IsItemClicked()) {
         selected = s;
      }
      if (!snapshot && ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
         auto delta = ImGui::GetIO().MouseDelta;
         s->SetAttribute("editorX", pos.x - origin.x + delta.x);
         s->SetAttribute("editorY", pos.y - origin.y + delta.y);
         moved = true;
      }
      ImGui::PopID();
   }
   ImGui::EndChild();
   return moved;
}

} // namespace BIEngine
