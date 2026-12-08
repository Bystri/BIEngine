#pragma once

#include "ActorComponent.h"
#include "../StdLib/SharedPtr.h"
#include "../StdLib/UniquePtr.h"
#include "../Graphics/Animator.h"
#include "../Graphics/AnimationGraph.h"
#include "../ProcessManager/Process.h"

namespace BIEngine {

class AnimationComponent : public ActorComponent {
public:
   static const ComponentId g_CompId;

   virtual ComponentId GetComponentId() const { return AnimationComponent::g_CompId; };

public:
   AnimationComponent();

   virtual bool Init(tinyxml2::XMLElement* pData) override;
   virtual void Activate() override;
   virtual void Deactivate() override;

   virtual void OnUpdate(const GameTimer& gt) override;

   virtual tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* pDoc) override;

   void PlayAnimation(const String& animName);
   void Stop();
   bool HasGraph() const { return static_cast<bool>(m_graphInstance); }
   const AnimationGraphInstance* GetActiveGraph() const { return m_pAnimator ? m_graphInstance.Get() : nullptr; }
   const String& GetGraphPath() const { return m_graphPath; }
   const Animator* GetAnimator() const { return m_pAnimator.Get(); }
   bool SetGraphFloat(const String& name, float value);

private:
   HashMap<String, SharedPtr<Animation>> m_animations;
   HashMap<String, String> m_animationPaths;
   SharedPtr<Animator> m_pAnimator;
   String m_graphPath;
   SharedPtr<AnimationGraphInstance> m_graphInstance;
};

static UniquePtr<ActorComponent> CreateAnimatorComponent()
{
   return MakeUnique<AnimationComponent>();
}
} // namespace BIEngine
