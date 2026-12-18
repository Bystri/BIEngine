#include "DirFile.h"

#include <filesystem>
#include <fstream>
#include <limits>

#include "ResourceKey.h"
#include "../Utilities/Logger.h"

namespace BIEngine {

bool DirFile::Init(const String& root)
{
   namespace fs = std::filesystem;
   End();
   if (root.Empty()) {
      Logger::WriteErrorLog("Empty asset directory");
      return false;
   }
   try {
      const auto directory = fs::absolute(fs::u8path(root.CStr())).lexically_normal();
      const fs::recursive_directory_iterator end;
      for (fs::recursive_directory_iterator it(directory); it != end; ++it) {
         const auto& path = it->path();
         if (it->is_directory()) {
            if (path.filename() == "__pycache__") {
               it.disable_recursion_pending();
            }
            continue;
         }
         if (!it->is_regular_file() || path.extension() == ".pyc") {
            continue;
         }

         const auto key = ResourceKey(path.lexically_relative(directory).generic_u8string().c_str());
         const String physicalPath(path.u8string().c_str());
         auto [existing, inserted] = m_index.Insert(key, GetNumFiles());
         if (!inserted) {
            Logger::WriteErrorLog("Duplicate asset '%s' in '%s' and '%s'", key.CStr(),
                                  m_files[existing->second].physicalPath.CStr(), physicalPath.CStr());
            End();
            return false;
         }
         const auto size = it->file_size();
         if (size >= (std::numeric_limits<int32_t>::max)()) {
            Logger::WriteErrorLog("Asset exceeds the resource size limit: %s", physicalPath.CStr());
            End();
            return false;
         }
         m_files.PushBack({key, physicalPath, static_cast<int32_t>(size)});
      }
   } catch (const fs::filesystem_error& error) {
      Logger::WriteErrorLog("Cannot mount '%s': %s", root.CStr(), error.what());
      End();
      return false;
   }
   return true;
}

void DirFile::End()
{
   m_index.Clear();
   m_files.Clear();
}

bool DirFile::ReadFile(int32_t index, void* buffer) const
{
   if (!buffer || index < 0 || index >= GetNumFiles()) {
      return false;
   }
   const auto& file = m_files[index];
   std::ifstream input(std::filesystem::u8path(file.physicalPath.CStr()), std::ios::binary);
   if (!input.read(static_cast<char*>(buffer), file.size) || input.peek() != std::char_traits<char>::eof()) {
      Logger::WriteErrorLog("Cannot read asset or size changed since indexing: %s", file.physicalPath.CStr());
      return false;
   }
   return true;
}

int32_t DirFile::Find(const String& path) const
{
   auto it = m_index.Find(ResourceKey(path));
   return it == m_index.CEnd() ? -1 : it->second;
}

} // namespace BIEngine
