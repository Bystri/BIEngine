#pragma once

#include "Animator.h"
#include "../ResourceCache/ResCache.h"
#include <tinyxml2.h>

namespace BIEngine {

class AnimationGraph : public IResourceExtraData {
   friend class AnimationGraphInstance;
public:
   static SharedPtr<AnimationGraph> Parse(const tinyxml2::XMLElement* root);
   String ToString() override { return "AnimationGraph"; }

private:
   struct Parameter { String name; float initial; };
   struct State { uint32_t id; String clip; };
   enum class Comparison { Greater, LessEqual };
   struct Condition { int32_t parameter; Comparison comparison; float value; };
   struct Transition {
      uint32_t id;
      int32_t from;
      int32_t to;
      float blendSeconds;
      bool atEnd;
      DynamicArray<Condition> conditions;
   };

   DynamicArray<Parameter> m_parameters;
   DynamicArray<State> m_states;
   DynamicArray<Transition> m_transitions;
   int32_t m_initialState = 0;
};

class AnimationGraphLoader : public IResourceLoader {
public:
   String GetPattern() override { return "*.biangraph"; }
   bool UseRawFile() override { return false; }
   bool DiscardRawBufferAfterLoad() override { return true; }
   uint32_t GetLoadedResourceSize(char*, uint32_t size) override { return size; }
   bool LoadResource(char* buffer, uint32_t size, SharedPtr<ResHandle> handle) override;
};

class AnimationGraphInstance {
public:
   static SharedPtr<AnimationGraphInstance> Bind(SharedPtr<const AnimationGraph> graph,
      const HashMap<String, SharedPtr<Animation>>& clips);
   void Reset(Animator& animator);
   bool SetFloat(const String& name, float value);
   void Update(float dt, Animator& animator);
   uint32_t GetStateId() const { return m_graph->m_states[m_state].id; }

private:
   const AnimationGraph::Transition* FindTransition(bool finished, bool endOnly) const;
   void Enter(const AnimationGraph::Transition& edge, Animator& animator);

   SharedPtr<const AnimationGraph> m_graph;
   DynamicArray<SharedPtr<Animation>> m_clips;
   DynamicArray<float> m_values;
   int32_t m_state = 0;
   float m_time = 0.0f;
};

} // namespace BIEngine
