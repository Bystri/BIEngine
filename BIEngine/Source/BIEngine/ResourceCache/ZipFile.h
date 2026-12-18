#pragma once

#include "../StdLib/String.h"
#include "../StdLib/UniquePtr.h"

namespace BIEngine {

class ZipFile {
public:
   ZipFile();
   ~ZipFile();

   bool Init(const String& path);
   void End();
   int32_t GetNumFiles() const;
   String GetFilename(int32_t index) const;
   int32_t GetFileLen(int32_t index) const;
   bool ReadFile(int32_t index, void* buffer);
   int32_t Find(const String& path) const;

private:
   struct Archive;
   UniquePtr<Archive> m_archive;
};
} // namespace BIEngine
