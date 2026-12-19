#include "PlayerComponent.h"

const BIEngine::ComponentId PlayerComponent::g_CompId = "PlayerComponent";

bool PlayerComponent::Init(tinyxml2::XMLElement*)
{
   return true;
}

tinyxml2::XMLElement* PlayerComponent::GenerateXml(tinyxml2::XMLDocument* pDoc)
{
   return pDoc->NewElement(GetComponentId().CStr());
}
