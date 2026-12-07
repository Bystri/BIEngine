#include "AnimationComponent.h"

#include "Actor.h"
#include "RenderComponent.h"
#include "../Graphics/AnimationLoader.h"

namespace BIEngine {

const ComponentId AnimationComponent::g_CompId = "AnimationComponent";

AnimationComponent::AnimationComponent()
   : ActorComponent(), m_animations(), m_pAnimator(nullptr)
{
}

bool AnimationComponent::Init(tinyxml2::XMLElement* pData)
{
   auto clips = m_animations;
   auto paths = m_animationPaths;
   for (tinyxml2::XMLElement* pAnimData = pData->FirstChildElement(); pAnimData; pAnimData = pAnimData->NextSiblingElement()) {
      const char* name = nullptr;
      const char* animPath = nullptr;

      pAnimData->QueryStringAttribute("name", &name);
      pAnimData->QueryStringAttribute("path", &animPath);

      if (!name || !animPath) {
         return false;
      }
      auto handle = ResCache::Get()->GetHandle(animPath);
      auto animationData = handle ? DynamicPointerCast<AnimationData>(handle->GetExtra()) : nullptr;

      if (animationData == nullptr) {
         return false;
      }

      clips[name] = animationData->GetAnimation();
      paths[name] = animPath;
   }

   const char* overridePath = pData->Attribute("graph");
   const String graphPath = overridePath ? String(overridePath) : m_graphPath;
   SharedPtr<AnimationGraphInstance> instance;
   if (!graphPath.Empty()) {
      auto handle = ResCache::Get()->GetHandle(graphPath);
      auto graph = handle ? DynamicPointerCast<AnimationGraph>(handle->GetExtra()) : nullptr;
      if (!graph) {
         return false;
      }
      instance = AnimationGraphInstance::Bind(graph, clips);
      if (!instance) {
         return false;
      }
   }
   m_animations = std::move(clips);
   m_animationPaths = std::move(paths);
   m_graphPath = graphPath;
   m_graphInstance = instance;
   if (instance && m_pAnimator) {
      instance->Reset(*m_pAnimator);
   }
   return true;
}

void AnimationComponent::Activate()
{
   m_pAnimator = MakeShared<Animator>(GetOwner());
   if (m_graphInstance) {
      m_graphInstance->Reset(*m_pAnimator);
   }
}

void AnimationComponent::Deactivate()
{
   m_pAnimator = nullptr;
}

void AnimationComponent::OnUpdate(const GameTimer& gt)
{
   if (m_graphInstance) {
      m_graphInstance->Update(gt.DeltaTime(), *m_pAnimator);
   } else {
      m_pAnimator->Update(gt.DeltaTime());
   }
}

tinyxml2::XMLElement* AnimationComponent::GenerateXml(tinyxml2::XMLDocument* pDoc)
{
   tinyxml2::XMLElement* pBaseElement = pDoc->NewElement(GetComponentId().CStr());
   if (m_graphInstance) {
      pBaseElement->SetAttribute("graph", m_graphPath.CStr());
   }

   for (const auto& anim : m_animationPaths) {
      tinyxml2::XMLElement* pAnimation = pDoc->NewElement("Animation");
      pAnimation->SetAttribute("name", anim.first.CStr());
      pAnimation->SetAttribute("path", anim.second.CStr());
      pBaseElement->LinkEndChild(pAnimation);
   }

   return pBaseElement;
}

void AnimationComponent::PlayAnimation(const String& animName)
{
   if (!m_graphInstance) {
      m_pAnimator->PlayAnimation(m_animations[animName]);
   }
}

void AnimationComponent::Stop()
{
   if (!m_graphInstance) {
      m_pAnimator->PlayAnimation(nullptr);
   }
}

bool AnimationComponent::SetGraphFloat(const String& name, float value)
{
   return m_graphInstance && m_graphInstance->SetFloat(name, value);
}

} // namespace BIEngine
