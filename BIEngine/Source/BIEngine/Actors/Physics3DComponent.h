#pragma once

#include "../StdLib/UniquePtr.h"
#include "ActorComponent.h"
#include "../Physics/Physics3D.h"

namespace BIEngine {

class Physics3DComponent : public ActorComponent {
public:
   static const ComponentId g_CompId;

   virtual ComponentId GetComponentId() const { return Physics3DComponent::g_CompId; };

public:
   Physics3DComponent();

   virtual bool Init(tinyxml2::XMLElement* pData) override;
   virtual void Activate() override;
   virtual void Deactivate() override;

   virtual tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* pDoc) override;

   bool IsBodyActive() const { return m_bodyActive; }
   IGamePhysics3D::BodyType GetBodyType() const { return m_bodyType; };

   void ApplyForce(const glm::vec3& direction);
   void ApplyTorque(const glm::vec3& torque);
   bool Translate(const glm::vec3& displ, const glm::vec3& rotation);
   const DynamicArray<IGamePhysics3D::Shape>& GetShapes() const { return m_shapes; }

   void SetVelocity(const glm::vec3& velocity);
   glm::vec3 GetVelocity() const;
   void SetAngularVelocity(const glm::vec3& angles);
   glm::vec3 GetAngularVelocity() const;
   void Stop();

protected:
   DynamicArray<IGamePhysics3D::Shape> m_shapes;
   IGamePhysics3D::BodyType m_bodyType;
   String m_density;
   String m_material;

   bool m_isTrigger;
   bool m_bodyActive = false;

   glm::vec3 m_angularFactor;

   SharedPtr<IGamePhysics3D> m_gamePhysics;
};

static UniquePtr<ActorComponent> CreatePhysics3DComponent()
{
   return MakeUnique<Physics3DComponent>();
}
} // namespace BIEngine
