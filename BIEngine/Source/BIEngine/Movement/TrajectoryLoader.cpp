#include "TrajectoryLoader.h"

#include <tinyxml2.h>

namespace {

    BIEngine::SharedPtr<BIEngine::Trajectory> ParseTrajectory(const char* buffer, uint32_t size)
    {
        if (!buffer || size == 0) {
            return nullptr;
        }
        tinyxml2::XMLDocument document;
        if (document.Parse(buffer, size) != tinyxml2::XML_SUCCESS) {
            return nullptr;
        }
        auto root = document.FirstChildElement("Trajectory");
        constexpr int32_t supportedVersion = 1;
        int32_t version = 0;
        if (!root || root->QueryIntAttribute("version", &version) != tinyxml2::XML_SUCCESS || version != supportedVersion) {
            return nullptr;
        }
        BIEngine::DynamicArray<BIEngine::TrajectoryKey> keys;
        for (auto element = root->FirstChildElement(); element; element = element->NextSiblingElement()) {
            if (BIEngine::String(element->Name()) != "Key") {
                return nullptr;
            }
            BIEngine::TrajectoryKey key;
            if (element->QueryDoubleAttribute("time", &key.time) != tinyxml2::XML_SUCCESS
                || element->QueryFloatAttribute("x", &key.transform.position.x) != tinyxml2::XML_SUCCESS
                || element->QueryFloatAttribute("y", &key.transform.position.y) != tinyxml2::XML_SUCCESS
                || element->QueryFloatAttribute("z", &key.transform.position.z) != tinyxml2::XML_SUCCESS) {
                return nullptr;
            }
            if (element->Attribute("qx") || element->Attribute("qy") || element->Attribute("qz") || element->Attribute("qw")) {
                if (element->QueryFloatAttribute("qx", &key.transform.rotation.x) != tinyxml2::XML_SUCCESS
                    || element->QueryFloatAttribute("qy", &key.transform.rotation.y) != tinyxml2::XML_SUCCESS
                    || element->QueryFloatAttribute("qz", &key.transform.rotation.z) != tinyxml2::XML_SUCCESS
                    || element->QueryFloatAttribute("qw", &key.transform.rotation.w) != tinyxml2::XML_SUCCESS) {
                    return nullptr;
                }
            }
            keys.PushBack(key);
        }
        return BIEngine::Trajectory::Create(keys);
    }

} // namespace

namespace BIEngine {


bool TrajectoryResourceLoader::LoadResource(char* rawBuffer, uint32_t rawSize, SharedPtr<ResHandle> handle)
{
   auto trajectory = ParseTrajectory(rawBuffer, rawSize);
   if (!trajectory || !handle) {
      return false;
   }
   handle->SetExtra(trajectory);
   return true;
}

} // namespace BIEngine
