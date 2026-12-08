#include "AnimationGraph.h"

#include <cmath>
#include <cstring>
#include "../Utilities/Logger.h"

namespace BIEngine {
namespace {
constexpr int32_t AnyState = -1;
template<class T, class Predicate>
int32_t FindIndex(const DynamicArray<T>& values, Predicate matches)
{
   for (int32_t i = 0; i < values.Size(); ++i) {
      if (matches(values[i])) {
         return i;
      }
   }
   return -1;
}

bool ReadFloat(const tinyxml2::XMLElement& element, const char* field, float& value)
{
   return element.QueryFloatAttribute(field, &value) == tinyxml2::XML_SUCCESS && std::isfinite(value);
}
}

SharedPtr<AnimationGraph> AnimationGraph::Parse(const tinyxml2::XMLElement* root)
{
   if (!root || std::strcmp(root->Name(), "AnimationGraph") != 0) {
      return nullptr;
   }
   auto graph = MakeShared<AnimationGraph>();
   auto stateIndex = [&](uint32_t id) {
      return FindIndex(graph->m_states, [&](const State& state) { return state.id == id; });
   };
   auto parameterIndex = [&](const char* name) {
      return FindIndex(graph->m_parameters, [&](const Parameter& p) { return p.name == name; });
   };
   for (auto* p = root->FirstChildElement("Float"); p; p = p->NextSiblingElement("Float")) {
      const char* name = p->Attribute("name");
      float initial = 0.0f;
      if (!name || !*name || parameterIndex(name) >= 0 || (p->Attribute("default") && !ReadFloat(*p, "default", initial))) {
         return nullptr;
      }
      graph->m_parameters.PushBack({name, initial});
   }
   for (auto* s = root->FirstChildElement("State"); s; s = s->NextSiblingElement("State")) {
      uint32_t id;
      const char* clip = s->Attribute("clip");
      if (s->QueryUnsignedAttribute("id", &id) != tinyxml2::XML_SUCCESS || stateIndex(id) >= 0 || !clip || !*clip) {
         return nullptr;
      }
      graph->m_states.PushBack({id, clip});
   }
   uint32_t initial;
   if (root->QueryUnsignedAttribute("initial", &initial) != tinyxml2::XML_SUCCESS) {
      return nullptr;
   }
   graph->m_initialState = stateIndex(initial);
   if (graph->m_initialState < 0) {
      return nullptr;
   }
   for (auto* t = root->FirstChildElement("Transition"); t; t = t->NextSiblingElement("Transition")) {
      Transition edge{};
      uint32_t from, to;
      const bool anyState = t->Attribute("from", "*") != nullptr;
      if (t->QueryUnsignedAttribute("id", &edge.id) != tinyxml2::XML_SUCCESS ||
          (!anyState && t->QueryUnsignedAttribute("from", &from) != tinyxml2::XML_SUCCESS) ||
          t->QueryUnsignedAttribute("to", &to) != tinyxml2::XML_SUCCESS ||
          !ReadFloat(*t, "blendSeconds", edge.blendSeconds) || edge.blendSeconds < 0.0f ||
          (t->Attribute("atEnd") && t->QueryBoolAttribute("atEnd", &edge.atEnd) != tinyxml2::XML_SUCCESS)) {
         return nullptr;
      }
      edge.from = anyState ? AnyState : stateIndex(from);
      edge.to = stateIndex(to);
      if ((!anyState && edge.from < 0) || edge.to < 0 || FindIndex(graph->m_transitions, [&](const Transition& other) { return other.id == edge.id; }) >= 0) {
         return nullptr;
      }
      for (auto* c = t->FirstChildElement(); c; c = c->NextSiblingElement()) {
         const char* parameter = c->Attribute("parameter");
         Condition condition{};
         if (std::strcmp(c->Name(), "Condition") != 0 || !parameter || !ReadFloat(*c, "value", condition.value)) {
            return nullptr;
         }
         condition.parameter = parameterIndex(parameter);
         if (condition.parameter < 0) {
            return nullptr;
         }
         if (c->Attribute("op", "gt")) {
            condition.comparison = Comparison::Greater;
         } else if (c->Attribute("op", "le")) {
            condition.comparison = Comparison::LessEqual;
         } else {
            return nullptr;
         }
         edge.conditions.PushBack(condition);
      }
      graph->m_transitions.PushBack(std::move(edge));
   }
   tinyxml2::XMLPrinter printer(nullptr, true);
   root->Accept(&printer);
   graph->m_debugDefinition.InsertEndChild(root->DeepClone(&graph->m_debugDefinition));
   constexpr uint64_t FnvOffset = 14695981039346656037ull;
   constexpr uint64_t FnvPrime = 1099511628211ull;
   uint64_t version = FnvOffset;
   for (const char* byte = printer.CStr(); *byte; ++byte) {
      version = (version ^ static_cast<uint8_t>(*byte)) * FnvPrime;
   }
   graph->m_version = version;
   return graph;
}

bool AnimationGraphLoader::LoadResource(char* buffer, uint32_t size, SharedPtr<ResHandle> handle)
{
   tinyxml2::XMLDocument doc;
   if (doc.Parse(buffer, size) == tinyxml2::XML_SUCCESS) {
      auto graph = AnimationGraph::Parse(doc.RootElement());
      if (graph) {
         handle->SetExtra(graph);
         return true;
      }
   }
   Logger::WriteErrorLog("Invalid animation graph: %s", handle->GetName().CStr());
   return false;
}

SharedPtr<AnimationGraphInstance> AnimationGraphInstance::Bind(SharedPtr<const AnimationGraph> graph,
   const HashMap<String, SharedPtr<Animation>>& clips)
{
   if (!graph) {
      return nullptr;
   }
   auto instance = MakeShared<AnimationGraphInstance>();
   instance->m_graph = graph;
   instance->m_state = graph->m_initialState;
   for (const auto& state : graph->m_states) {
      const auto clip = clips.Find(state.clip);
      if (clip == clips.CEnd() || !clip->second) {
         Logger::WriteErrorLog("Animation graph state %u needs clip '%s'", state.id, state.clip.CStr());
         return nullptr;
      }
      instance->m_clips.PushBack(clip->second);
   }
   for (const auto& p : graph->m_parameters) {
      instance->m_values.PushBack(p.initial);
   }
   return instance;
}

void AnimationGraphInstance::Reset(Animator& animator)
{
   m_lastTransition = nullptr;
   m_state = m_graph->m_initialState;
   m_time = 0.0f;
   for (int32_t i = 0; i < m_values.Size(); ++i) {
      m_values[i] = m_graph->m_parameters[i].initial;
   }
   animator.PlayAnimation(m_clips[m_state], 0.0f);
}

bool AnimationGraphInstance::SetFloat(const String& name, float value)
{
   const auto index = FindIndex(m_graph->m_parameters, [&](const auto& p) { return p.name == name; });
   if (index < 0 || !std::isfinite(value)) {
      return false;
   }
   m_values[index] = value;
   return true;
}

const AnimationGraph::Transition* AnimationGraphInstance::FindTransition(bool finished, bool endOnly) const
{
   // Document order is the priority when multiple outgoing edges match.
   for (const auto& edge : m_graph->m_transitions) {
      const bool fromCurrent = edge.from == AnyState ? edge.to != m_state : edge.from == m_state;
      if (!fromCurrent || (edge.atEnd && !finished) || (endOnly && !edge.atEnd)) {
         continue;
      }
      bool matches = true;
      for (const auto& c : edge.conditions) {
         const float value = m_values[c.parameter];
         if (c.comparison == AnimationGraph::Comparison::Greater ? value <= c.value : value > c.value) {
            matches = false;
            break;
         }
      }
      if (matches) {
         return &edge;
      }
   }
   return nullptr;
}

void AnimationGraphInstance::Enter(const AnimationGraph::Transition& edge, Animator& animator)
{
   m_previousStateId = GetStateId();
   m_lastTransition = &edge;
   m_triggerValues.Clear();
   for (const auto& condition : edge.conditions) {
      m_triggerValues.PushBack(m_values[condition.parameter]);
   }
   m_state = edge.to;
   m_time = 0.0f;
   animator.PlayAnimation(m_clips[m_state], edge.blendSeconds);
}

void AnimationGraphInstance::WriteDebugSnapshot(tinyxml2::XMLElement& snapshot, const Animator& animator) const
{
   snapshot.SetAttribute("version", GetVersion());
   snapshot.SetAttribute("state", GetStateId());
   snapshot.SetAttribute("time", animator.GetMainTime());
   snapshot.SetAttribute("weight", animator.GetMainWeight());
   for (int32_t i = 0; i < m_values.Size(); ++i) {
      auto* value = snapshot.InsertNewChildElement("Parameter");
      value->SetAttribute("name", m_graph->m_parameters[i].name.CStr());
      value->SetAttribute("value", m_values[i]);
   }
   if (m_lastTransition) {
      auto* last = snapshot.InsertNewChildElement("LastTransition");
      last->SetAttribute("id", m_lastTransition->id);
      last->SetAttribute("from", m_previousStateId);
      last->SetAttribute("to", GetStateId());
      last->SetAttribute("atEnd", m_lastTransition->atEnd);
      last->SetAttribute("blending", animator.IsBlending());
      last->SetAttribute("frozen", animator.HasFrozenSource());
      last->SetAttribute("sourceTime", animator.GetSourceTime());
      for (int32_t i = 0; i < m_lastTransition->conditions.Size(); ++i) {
         const auto& c = m_lastTransition->conditions[i];
         auto* trigger = last->InsertNewChildElement("Trigger");
         trigger->SetAttribute("name", m_graph->m_parameters[c.parameter].name.CStr());
         trigger->SetAttribute("actual", m_triggerValues[i]);
         trigger->SetAttribute("op", c.comparison == AnimationGraph::Comparison::Greater ? ">" : "<=");
         trigger->SetAttribute("threshold", c.value);
      }
   }
}

void AnimationGraphInstance::Update(float dt, Animator& animator)
{
   const auto& clip = m_clips[m_state];
   if (auto* edge = FindTransition(!clip->IsLooped() && m_time >= clip->GetDurationSeconds(), false)) {
      Enter(*edge, animator);
   }
   const auto& current = m_clips[m_state];
   const float duration = current->GetDurationSeconds();
   const float remaining = duration - m_time;
   if (!current->IsLooped() && remaining > 0.0f && dt >= remaining) {
      if (auto* edge = FindTransition(true, true)) {
         animator.Update(remaining);
         Enter(*edge, animator);
         dt -= remaining;
      }
   }
   animator.Update(dt);
   m_time = glm::min(m_time + dt, m_clips[m_state]->GetDurationSeconds());
}
} // namespace BIEngine
