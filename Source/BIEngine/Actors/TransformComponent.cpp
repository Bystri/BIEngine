#include "TransformComponent.h"

#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/euler_angles.hpp>

#include "../StdLib/String.h"
#include "../StdLib/Assert.h"
#include "../Utilities/Logger.h"
#include "../Actors/Actor.h"

namespace BIEngine {

const ComponentId TransformComponent::g_CompId = "TransformComponent";

bool TransformComponent::Init(tinyxml2::XMLElement* pData)
{
   Assert(pData, "Bad arguments provided for initialization to Transorm Component");

   tinyxml2::XMLElement* pPositionElement = pData->FirstChildElement("Position");
   if (pPositionElement) {
      double x = 0;
      double y = 0;
      double z = 0;
      pPositionElement->QueryDoubleAttribute("x", &x);
      pPositionElement->QueryDoubleAttribute("y", &y);
      pPositionElement->QueryDoubleAttribute("z", &z);
      SetLocalPosition(glm::vec3(x, y, z));
   }

   tinyxml2::XMLElement* pSizeElement = pData->FirstChildElement("Size");
   if (pSizeElement) {
      double w = 0;
      double h = 0;
      double d = 0;
      pSizeElement->QueryDoubleAttribute("w", &w);
      pSizeElement->QueryDoubleAttribute("h", &h);
      pSizeElement->QueryDoubleAttribute("d", &d);
      SetLocalSize(glm::vec3(w, h, d));
   }

   tinyxml2::XMLElement* pRotationElement = pData->FirstChildElement("Rotation");
   if (pRotationElement) {
      double x = 0;
      double y = 0;
      double z = 0;
      pRotationElement->QueryDoubleAttribute("x", &x);
      pRotationElement->QueryDoubleAttribute("y", &y);
      pRotationElement->QueryDoubleAttribute("z", &z);
      SetLocalRotation(glm::vec3(x, y, z));
   }

   m_localTransform = recalculateLocalTransformMatrix();
   updateWorldTransformMatrix();

   return true;
}

tinyxml2::XMLElement* TransformComponent::GenerateXml(tinyxml2::XMLDocument* pDoc)
{
   tinyxml2::XMLElement* pBaseElement = pDoc->NewElement(GetComponentId().CStr());

   tinyxml2::XMLElement* pPosition = pDoc->NewElement("Position");
   pPosition->SetAttribute("x", ToString(m_localPos.x).CStr());
   pPosition->SetAttribute("y", ToString(m_localPos.y).CStr());
   pPosition->SetAttribute("z", ToString(m_localPos.z).CStr());
   pBaseElement->LinkEndChild(pPosition);

   tinyxml2::XMLElement* pSize = pDoc->NewElement("Size");
   pSize->SetAttribute("w", ToString(m_localSize.x).CStr());
   pSize->SetAttribute("h", ToString(m_localSize.y).CStr());
   pSize->SetAttribute("d", ToString(m_localSize.z).CStr());
   pBaseElement->LinkEndChild(pSize);

   tinyxml2::XMLElement* pRotation = pDoc->NewElement("Rotation");
   pRotation->SetAttribute("x", ToString(m_localRot.x).CStr());
   pRotation->SetAttribute("y", ToString(m_localRot.y).CStr());
   pRotation->SetAttribute("z", ToString(m_localRot.z).CStr());
   pBaseElement->LinkEndChild(pRotation);

   return pBaseElement;
}

void TransformComponent::OnUpdate(const GameTimer& gt)
{
   updateWorldTransformMatrix();
}

void TransformComponent::SetLocalPosition(const glm::vec3& pos)
{
   m_localPos = pos;
   m_localTransform = recalculateLocalTransformMatrix();
   updateWorldTransformMatrix();
}

void TransformComponent::SetLocalRotation(const glm::vec3& rot)
{
   m_localRot = rot;
   m_localTransform = recalculateLocalTransformMatrix();
   updateWorldTransformMatrix();
}

void TransformComponent::SetLocalSize(const glm::vec3& size)
{
   m_localSize = size;
   m_localTransform = recalculateLocalTransformMatrix();
   updateWorldTransformMatrix();
}

void TransformComponent::SetLocalTransformMatrix(const glm::mat4& trans)
{
   applyLocalTransformMatrix(trans);
   updateWorldTransformMatrix();
}

void TransformComponent::SetWorldTransformMatrix(const glm::mat4& trans)
{
   glm::mat4 localTransform = trans;
   if (GetOwner()->GetParent()) {
      auto pParentTransform = GetOwner()->GetParent()->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
      if (pParentTransform) {
         localTransform = pParentTransform->GetWorldToLocalTransformMatrix() * trans;
      }
   }

   SetLocalTransformMatrix(localTransform);
}

glm::vec3 TransformComponent::GetDir() const
{
   glm::vec4 dir = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);

   const glm::mat4 transformX = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.x), glm::vec3(1.0f, 0.0f, 0.0f));
   const glm::mat4 transformY = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.y), glm::vec3(0.0f, 1.0f, 0.0f));
   const glm::mat4 transformZ = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.z), glm::vec3(0.0f, 0.0f, 1.0f));

   const glm::mat4 roationMatrix = transformZ * transformY * transformX;

   dir = roationMatrix * dir;

   return glm::vec3(dir);
}

glm::vec3 TransformComponent::GetRight() const
{
   glm::vec4 dir = glm::vec4(0.0f, 0.0f, 1.0f, 0.0f);

   const glm::mat4 transformX = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.x), glm::vec3(1.0f, 0.0f, 0.0f));
   const glm::mat4 transformY = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.y), glm::vec3(0.0f, 1.0f, 0.0f));
   const glm::mat4 transformZ = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.z), glm::vec3(0.0f, 0.0f, 1.0f));

   const glm::mat4 roationMatrix = transformZ * transformY * transformX;

   dir = roationMatrix * dir;

   return glm::vec3(dir);
}

void TransformComponent::SetPosition(const glm::vec3& pos)
{
   glm::mat4 worldTransform = m_worldTransform;
   worldTransform[3] = glm::vec4(pos, 1.0f);
   SetWorldTransformMatrix(worldTransform);
}

void TransformComponent::SetRotation(const glm::vec3& rot)
{
   m_worldRot = rot;
   m_worldTransform = recalculateWorldTransformMatrix();
   SetWorldTransformMatrix(m_worldTransform);
}

void TransformComponent::SetSize(const glm::vec3& size)
{
   m_worldSize = size;
   m_worldTransform = recalculateWorldTransformMatrix();
   SetWorldTransformMatrix(m_worldTransform);
}

glm::mat4 TransformComponent::recalculateLocalTransformMatrix()
{
   const glm::mat4 transformX = glm::rotate(glm::mat4(1.0f), glm::radians(m_localRot.x), glm::vec3(1.0f, 0.0f, 0.0f));
   const glm::mat4 transformY = glm::rotate(glm::mat4(1.0f), glm::radians(m_localRot.y), glm::vec3(0.0f, 1.0f, 0.0f));
   const glm::mat4 transformZ = glm::rotate(glm::mat4(1.0f), glm::radians(m_localRot.z), glm::vec3(0.0f, 0.0f, 1.0f));

   const glm::mat4 roationMatrix = transformZ * transformY * transformX;

   // translation * rotation * scale
   return glm::translate(glm::mat4(1.0f), m_localPos) *
                      roationMatrix *
                      glm::scale(glm::mat4(1.0f), m_localSize);
}

glm::mat4 TransformComponent::recalculateWorldTransformMatrix()
{
   const glm::mat4 transformX = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.x), glm::vec3(1.0f, 0.0f, 0.0f));
   const glm::mat4 transformY = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.y), glm::vec3(0.0f, 1.0f, 0.0f));
   const glm::mat4 transformZ = glm::rotate(glm::mat4(1.0f), glm::radians(m_worldRot.z), glm::vec3(0.0f, 0.0f, 1.0f));

   const glm::mat4 roationMatrix = transformZ * transformY * transformX;

   // translation * rotation * scale
   return glm::translate(glm::mat4(1.0f), m_worldPos) *
                      roationMatrix *
                      glm::scale(glm::mat4(1.0f), m_worldSize);

}

void TransformComponent::updateWorldTransformMatrix()
{
   if (GetOwner()->GetParent()) {
      SharedPtr<TransformComponent> pTransformComponent = GetOwner()->GetParent()->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();

      if (pTransformComponent != nullptr) {
         m_worldTransform = pTransformComponent->GetWorldTransformMatrix() * m_localTransform;
      } else {
         m_worldTransform = m_localTransform;
      }
   } else {
      m_worldTransform = m_localTransform;
   }

   applyWorldTransformMatrix(m_worldTransform);
}

void TransformComponent::applyWorldTransformMatrix(const glm::mat4& trans)
{
   glm::quat qRotation;
   glm::vec3 translation;
   glm::vec3 skew;
   glm::vec4 perspective;
   glm::decompose(trans, m_worldSize, qRotation, m_worldPos, skew, perspective);

   m_worldRot = glm::eulerAngles(qRotation);
   m_worldRot.x = glm::degrees(m_worldRot.x);
   m_worldRot.y = glm::degrees(m_worldRot.y);
   m_worldRot.z = glm::degrees(m_worldRot.z);

}

void TransformComponent::applyLocalTransformMatrix(const glm::mat4& trans)
{
   glm::quat qRotation;
   glm::vec3 translation;
   glm::vec3 skew;
   glm::vec4 perspective;
   glm::decompose(trans, m_localSize, qRotation, m_localPos, skew, perspective);

   m_localRot = glm::eulerAngles(qRotation);
   m_localRot.x = glm::degrees(m_localRot.x);
   m_localRot.y = glm::degrees(m_localRot.y);
   m_localRot.z = glm::degrees(m_localRot.z);

   m_localTransform = trans;
}

} // namespace BIEngine
