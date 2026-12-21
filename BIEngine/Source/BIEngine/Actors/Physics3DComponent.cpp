#include "Physics3DComponent.h"

#include <cmath>

#include "TransformComponent.h"
#include "../Physics/Physics3D.h"
#include "../Utilities/String.h"
#include "../EngineCore/GameApp.h"

namespace BIEngine {

const ComponentId Physics3DComponent::g_CompId = "Physics3DComponent";

namespace {
using Shape = IGamePhysics3D::Shape;
using Element = tinyxml2::XMLElement;

bool ReadFloat(const Element* node, const char* name, float& value)
{
   return node->QueryFloatAttribute(name, &value) == tinyxml2::XML_SUCCESS && std::isfinite(value);
}

bool ReadVector(const Element* node, glm::vec3& value)
{
   return ReadFloat(node, "x", value.x) && ReadFloat(node, "y", value.y) && ReadFloat(node, "z", value.z);
}

bool ReadShape(const Element* node, Shape& shape)
{
   if ((node->Attribute("x") || node->Attribute("y") || node->Attribute("z")) && !ReadVector(node, shape.center)) {
      return false;
   }

   const String tag(node->Name());
   if (tag == "Box") {
      shape.type = Shape::Type::Box;
      return ReadFloat(node, "width", shape.dimensions.x) && ReadFloat(node, "height", shape.dimensions.y) && ReadFloat(node, "depth", shape.dimensions.z) && glm::all(glm::greaterThanEqual(shape.dimensions, glm::vec3(0))) && shape.dimensions != glm::vec3(0);
   }

   if (tag == "Sphere" || tag == "Capsule") {
      shape.type = tag == "Sphere" ? Shape::Type::Sphere : Shape::Type::Capsule;
      return ReadFloat(node, "radius", shape.radius) && shape.radius > 0 && (shape.type == Shape::Type::Sphere || (ReadFloat(node, "height", shape.height) && shape.height >= 0));
   }

   if (tag != "TriangleMesh") {
      return false;
   }

   shape.type = Shape::Type::TriangleMesh;
   for (auto child = node->FirstChildElement(); child; child = child->NextSiblingElement()) {
      const String name(child->Name());
      if (name == "Vertex") {
         if (!ReadVector(child, shape.vertices.EmplaceBack())) {
            return false;
         }
      } else if (name == "Triangle") {
         auto& face = shape.triangles.EmplaceBack();
         if (child->QueryIntAttribute("a", &face.x) || child->QueryIntAttribute("b", &face.y) || child->QueryIntAttribute("c", &face.z)) {
            return false;
         }
      } else {
         return false;
      }
   }
   for (const auto& face : shape.triangles) {
      for (int i = 0; i < 3; ++i) {
         if (face[i] < 0 || static_cast<SizeT>(face[i]) >= shape.vertices.Size()) {
            return false;
         }
      }
   }

   return !shape.triangles.Empty();
}

void WriteVector(Element* node, const glm::vec3& value)
{
   node->SetAttribute("x", value.x);
   node->SetAttribute("y", value.y);
   node->SetAttribute("z", value.z);
}

void WriteShape(tinyxml2::XMLDocument* doc, Element* shapes, const Shape& shape)
{
   Element* node = nullptr;
   switch (shape.type) {
      case Shape::Type::Box:
         node = doc->NewElement("Box");
         node->SetAttribute("width", shape.dimensions.x);
         node->SetAttribute("height", shape.dimensions.y);
         node->SetAttribute("depth", shape.dimensions.z);
         break;
      case Shape::Type::Capsule:
         node = doc->NewElement("Capsule");
         node->SetAttribute("height", shape.height);
         node->SetAttribute("radius", shape.radius);
         break;
      case Shape::Type::Sphere:
         node = doc->NewElement("Sphere");
         node->SetAttribute("radius", shape.radius);
         break;
      case Shape::Type::TriangleMesh:
         node = doc->NewElement("TriangleMesh");
         for (const auto& v : shape.vertices) {
            auto child = doc->NewElement("Vertex");
            WriteVector(child, v);
            node->LinkEndChild(child);
         }
         for (const auto& f : shape.triangles) {
            auto child = doc->NewElement("Triangle");
            child->SetAttribute("a", f.x);
            child->SetAttribute("b", f.y);
            child->SetAttribute("c", f.z);
            node->LinkEndChild(child);
         }
         break;
   }

   if (shape.center != glm::vec3(0)) {
      WriteVector(node, shape.center);
   }

   shapes->LinkEndChild(node);
}
} // namespace

Physics3DComponent::Physics3DComponent()
   : m_bodyType(IGamePhysics3D::BodyType::DYNAMIC), m_isTrigger(false), m_angularFactor(1.0f)
{
}

bool Physics3DComponent::Init(tinyxml2::XMLElement* pData)
{
   m_gamePhysics = g_pApp->m_pGameLogic->GetGamePhysics3D();
   if (!m_gamePhysics) {
      return false;
   }

   if (pData->FirstChildElement("Shape") || pData->FirstChildElement("Scale"))
      return false;
   auto bodyType = m_bodyType;
   tinyxml2::XMLElement* pBodyType = pData->FirstChildElement("BodyType");
   if (pBodyType) {
      if (!pBodyType->GetText()) {
         return false;
      }
      String typeStr = pBodyType->GetText();
      if (typeStr == "Dynamic") {
         bodyType = IGamePhysics3D::BodyType::DYNAMIC;
      } else if (typeStr == "Kinematic") {
         bodyType = IGamePhysics3D::BodyType::KINEMATIC;
      } else if (typeStr == "Static") {
         bodyType = IGamePhysics3D::BodyType::STATIC;
      } else {
         return false;
      }
   }

   DynamicArray<Shape> parsed;
   auto shapes = pData->FirstChildElement("Shapes");
   if (shapes) {
      for (auto node = shapes->FirstChildElement(); node; node = node->NextSiblingElement()) {
         if (!ReadShape(node, parsed.EmplaceBack())) {
            Logger::WriteErrorLog("Invalid physics shape: %s", node->Name());
            return false;
         }
      }
   }
   const auto& effectiveShapes = shapes ? parsed : m_shapes;
   if (effectiveShapes.Empty())
   {
       return false;
   }

   for (const auto& shape : effectiveShapes) {
      if (shape.type == Shape::Type::TriangleMesh && bodyType != IGamePhysics3D::BodyType::STATIC) {
         Logger::WriteErrorLog("TriangleMesh requires a static Physics3DComponent");
         return false;
      }
   }

   if (shapes)
   {
       m_shapes = std::move(parsed);
   }
   m_bodyType = bodyType;

   tinyxml2::XMLElement* pDensity = pData->FirstChildElement("Density");
   if (pDensity && pDensity->GetText()) {
      m_density = pDensity->FirstChild()->Value();
   }

   tinyxml2::XMLElement* pMaterial = pData->FirstChildElement("PhysicsMaterial");
   if (pMaterial && pMaterial->GetText()) {
      m_material = pMaterial->FirstChild()->Value();
   }

   tinyxml2::XMLElement* pParamsElement = pData->FirstChildElement("Params");
   if (pParamsElement) {
      pParamsElement->QueryBoolAttribute("isTrigger", &m_isTrigger);
   }

   tinyxml2::XMLElement* pAngularFactor = pData->FirstChildElement("AngularFactor");
   if (pAngularFactor) {
      double x = 0;
      double y = 0;
      double z = 0;
      pAngularFactor->QueryDoubleAttribute("x", &x);
      pAngularFactor->QueryDoubleAttribute("y", &y);
      pAngularFactor->QueryDoubleAttribute("z", &z);
      m_angularFactor = glm::vec3(x, y, z);
   }

   return true;
}

void Physics3DComponent::Activate()
{
   SharedPtr<TransformComponent> pTransformComponent = GetOwner()->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();

   IGamePhysics3D::ShapeCreationParams creationParams;
   creationParams.actorId = GetOwner()->GetId();
   creationParams.bodyType = m_bodyType;
   creationParams.pos = pTransformComponent->GetPosition();
   creationParams.eulerAngles = pTransformComponent->GetRotation();
   creationParams.angularFactor = m_angularFactor;
   creationParams.densityStr = m_density;
   creationParams.physicsMaterial = m_material;
   creationParams.isTrigger = m_isTrigger;

   m_gamePhysics->AddShapes(m_shapes, creationParams);
   m_bodyActive = true;
}

void Physics3DComponent::Deactivate()
{
   m_gamePhysics->RemoveActor(GetOwner()->GetId());
   m_bodyActive = false;
}

tinyxml2::XMLElement* Physics3DComponent::GenerateXml(tinyxml2::XMLDocument* pDoc)
{
   tinyxml2::XMLElement* pBaseElement = pDoc->NewElement(GetComponentId().CStr());

   auto shapes = pDoc->NewElement("Shapes");
   for (const auto& shape : m_shapes)
      WriteShape(pDoc, shapes, shape);
   pBaseElement->LinkEndChild(shapes);

   // BodyType
   tinyxml2::XMLElement* pBodyType = pDoc->NewElement("BodyType");
   tinyxml2::XMLText* pBodyTypeText = nullptr;
   switch (m_bodyType) {
      case IGamePhysics3D::BodyType::DYNAMIC:
         pBodyTypeText = pDoc->NewText("Dynamic");
         break;
      case IGamePhysics3D::BodyType::KINEMATIC:
         pBodyTypeText = pDoc->NewText("Kinematic");
         break;
      case IGamePhysics3D::BodyType::STATIC:
         pBodyTypeText = pDoc->NewText("Static");
         break;
      default:
         Logger::WriteLog(Logger::LogType::ERROR, "Unrecognized phycics body shape type in Physics3DComponent for actor with ActorID: " + ToString(GetOwner()->GetId()));
   }
   pBodyType->LinkEndChild(pBodyTypeText);
   pBaseElement->LinkEndChild(pBodyType);

   // Density
   tinyxml2::XMLElement* pDensity = pDoc->NewElement("Density");
   tinyxml2::XMLText* pDensityText = pDoc->NewText(m_density.CStr());
   pDensity->LinkEndChild(pDensityText);
   pBaseElement->LinkEndChild(pDensity);

   // PhysicsMaterial
   tinyxml2::XMLElement* pPhysicsMaterial = pDoc->NewElement("PhysicsMaterial");
   tinyxml2::XMLText* pPhysicsMaterialText = pDoc->NewText(m_material.CStr());
   pPhysicsMaterial->LinkEndChild(pPhysicsMaterialText);
   pBaseElement->LinkEndChild(pPhysicsMaterial);

   tinyxml2::XMLElement* pParamsElement = pDoc->NewElement("Params");
   pParamsElement->SetAttribute("isTrigger", m_isTrigger);
   pBaseElement->LinkEndChild(pParamsElement);

   tinyxml2::XMLElement* pAngularFactorElement = pDoc->NewElement("AngularFactor");
   pAngularFactorElement->SetAttribute("x", ToString(m_angularFactor.x).CStr());
   pAngularFactorElement->SetAttribute("y", ToString(m_angularFactor.y).CStr());
   pAngularFactorElement->SetAttribute("z", ToString(m_angularFactor.z).CStr());
   pBaseElement->LinkEndChild(pAngularFactorElement);

   return pBaseElement;
}

void Physics3DComponent::ApplyForce(const glm::vec3& direction)
{
   m_gamePhysics->ApplyForce(direction, GetOwner()->GetId());
}

void Physics3DComponent::ApplyTorque(const glm::vec3& torque)
{
   m_gamePhysics->ApplyTorque(torque, GetOwner()->GetId());
}

bool Physics3DComponent::Translate(const glm::vec3& displ, const glm::vec3& rotation)
{
   return m_gamePhysics->Translate(GetOwner()->GetId(), displ, rotation);
}

glm::vec3 Physics3DComponent::GetVelocity() const
{
   return m_gamePhysics->GetVelocity(GetOwner()->GetId());
}

void Physics3DComponent::SetVelocity(const glm::vec3& velocity)
{
   m_gamePhysics->SetVelocity(GetOwner()->GetId(), velocity);
}

void Physics3DComponent::SetAngularVelocity(const glm::vec3& angles)
{
   m_gamePhysics->SetAngularVelocity(GetOwner()->GetId(), angles);
}

glm::vec3 Physics3DComponent::GetAngularVelocity() const
{
   return m_gamePhysics->GetAngularVelocity(GetOwner()->GetId());
}

void Physics3DComponent::Stop()
{
   return m_gamePhysics->StopActor(GetOwner()->GetId());
}

} // namespace BIEngine
