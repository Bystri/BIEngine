#pragma once

#include "ResCache.h"

namespace BIEngine {

class ResourceFileSystem final : public IResourceFile {
public:
   // Mount all sources before passing the file system to ResCache::Create.
   bool Mount(SharedPtr<IResourceFile> source);
   bool Open() override;
   int32_t GetRawResourceSize(const String& name) override;
   int32_t GetRawResource(const String& name, char* buffer) override;
   int32_t GetNumResources() const override { return static_cast<int32_t>(m_entries.Size()); }
   String GetResourceName(int32_t index) const override;

   static SharedPtr<ResourceFileSystem> FromConfig(const String& path);

private:
   struct Entry {
      IResourceFile* source;
      String name;
   };

   const Entry* Find(const String& name) const;
   bool BuildIndex();

   enum class State { Configuring, Opening, Ready };
   State m_state = State::Configuring;
   DynamicArray<SharedPtr<IResourceFile>> m_sources;
   HashMap<String, int32_t> m_index;
   DynamicArray<Entry> m_entries;
};

} // namespace BIEngine
