#pragma once

#include "../StdLib/String.h"
#include "../StdLib/HashMap.h"
#include "../StdLib/DynamicArray.h"

namespace BIEngine {

class DirFile {
public:
   bool Init(const String& root);
   void End();

   int32_t GetNumFiles() const { return static_cast<int32_t>(m_files.Size()); }
   String GetFilename(int32_t index) const { return m_files[index].name; }
   int32_t GetFileLen(int32_t index) const { return m_files[index].size; }
   bool ReadFile(int32_t index, void* buffer) const;
   int32_t Find(const String& path) const;

private:
   struct FileData {
      String name;
      String physicalPath;
      int32_t size;
   };

   DynamicArray<FileData> m_files;
   HashMap<String, int32_t> m_index;
};
} // namespace BIEngine
