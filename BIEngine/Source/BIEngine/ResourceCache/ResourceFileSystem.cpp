#include "ResourceFileSystem.h"

#include <cstdio>
#include <filesystem>
#include <limits>
#include <tinyxml2.h>
#include "ResourceKey.h"
#include "../Utilities/Logger.h"

namespace BIEngine {

bool ResourceFileSystem::Mount(SharedPtr<IResourceFile> source)
{
   if (m_state != State::Configuring || !source || source.Get() == this) {
      return false;
   }
   m_sources.PushBack(source);
   return true;
}

bool ResourceFileSystem::Open()
{
   if (m_state != State::Configuring) {
      return m_state == State::Ready;
   }
   m_state = State::Opening;
   if (!BuildIndex()) {
      m_entries.Clear();
      m_index.Clear();
      m_state = State::Configuring;
      return false;
   }
   m_state = State::Ready;
   return true;
}

bool ResourceFileSystem::BuildIndex()
{
   for (const auto& source : m_sources) {
      if (!source->Open()) {
         Logger::WriteErrorLog("Cannot open resource source '%s'", source->GetSourceName().CStr());
         return false;
      }
      const auto count = source->GetNumResources();
      if (count < 0 || count > (std::numeric_limits<int32_t>::max)() - GetNumResources()) {
         return false;
      }
      for (int32_t i = 0; i < count; ++i) {
         const auto name = source->GetResourceName(i);
         if (name.Empty()) {
            return false;
         }
         const auto key = ResourceKey(name);
         auto [existing, inserted] = m_index.Insert(key, GetNumResources());
         if (!inserted) {
            const auto* previous = m_entries[existing->second].source;
            Logger::WriteErrorLog("Duplicate asset '%s' in '%s' and '%s'", key.CStr(),
                                  previous->GetSourceName().CStr(), source->GetSourceName().CStr());
            return false;
         }
         m_entries.PushBack({source.Get(), name});
      }
   }
   return !m_sources.Empty();
}

const ResourceFileSystem::Entry* ResourceFileSystem::Find(const String& name) const
{
   auto it = m_index.Find(ResourceKey(name));
   return it == m_index.CEnd() ? nullptr : &m_entries[it->second];
}

int32_t ResourceFileSystem::GetRawResourceSize(const String& name)
{
   const auto* entry = Find(name);
   return entry ? entry->source->GetRawResourceSize(entry->name) : -1;
}

int32_t ResourceFileSystem::GetRawResource(const String& name, char* buffer)
{
   const auto* entry = Find(name);
   return entry && buffer ? entry->source->GetRawResource(entry->name, buffer) : 0;
}

String ResourceFileSystem::GetResourceName(int32_t index) const
{
   return index >= 0 && index < GetNumResources() ? m_entries[index].name : String();
}

SharedPtr<ResourceFileSystem> ResourceFileSystem::FromConfig(const String& path)
{
   namespace fs = std::filesystem;
   const auto config = fs::u8path(path.CStr());
   auto* file = _wfopen(config.c_str(), L"rb");
   if (!file) {
      Logger::WriteErrorLog("Cannot open %s", path.CStr());
      return nullptr;
   }
   tinyxml2::XMLDocument document;
   const auto status = document.LoadFile(file);
   fclose(file);
   const auto* root = document.FirstChildElement("ResourceFileSystem");
   if (status != tinyxml2::XML_SUCCESS || !root || !root->FirstChildElement()) {
      Logger::WriteErrorLog("Invalid or empty %s", path.CStr());
      return nullptr;
   }

   auto result = MakeShared<ResourceFileSystem>();
   for (auto* mount = root->FirstChildElement(); mount; mount = mount->NextSiblingElement()) {
      const auto* location = mount->Attribute("path");
      if (String(mount->Name()) != "Mount" || !location || !*location) {
         Logger::WriteErrorLog("Expected a Mount with a path in %s", path.CStr());
         return nullptr;
      }
      const auto resolved = (config.parent_path() / fs::u8path(location)).lexically_normal();
      const String sourcePath(resolved.generic_u8string().c_str());
      if (mount->Attribute("type", "Directory")) {
         result->Mount(MakeShared<ResourceDirFile>(sourcePath));
      } else if (mount->Attribute("type", "Zip")) {
         result->Mount(MakeShared<ResourceZipFile>(sourcePath));
      } else {
         Logger::WriteErrorLog("Expected Directory or Zip for '%s' in %s", location, path.CStr());
         return nullptr;
      }
   }
   return result;
}

} // namespace BIEngine
