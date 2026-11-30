#include "DirFile.h"

#include <filesystem>
#include <fstream>

#include "../StdLib/Algorithm.h"

namespace BIEngine {

bool DirFile::Init(const String& resFileName)
{
   End();
   m_resFileName = resFileName;

   const std::filesystem::path resPath{resFileName.CStr()};

   if (resPath.empty())
      return false;

   int i = 0;

   for (const auto& dir_entry : std::filesystem::recursive_directory_iterator(resPath)) {
      String path(std::filesystem::relative(dir_entry.path(), resPath).string().c_str());

      // Меняем разделите директорий Windows на разделители в стиле POSIX
      // Топорный метод, из-за того, что в POSIX системах символ '\' - является корретным символо в имени файла и мы, тем самым, можем его из-за этого переименовать
      // TODO: если этот проект доберется до сборки под Linux, надо ограничеть этот кусок ifdefine или чем-то похожим или молится, что в CPP2X дадут возможность выбирать стиль разделителей
      Replace(path.Begin(), path.End(), '\\', '/');

      Transform(path.Begin(), path.End(), path.Begin(), [](unsigned char c) { return std::tolower(c); });

      m_fileDatas.PushBack({path, static_cast<unsigned int>(dir_entry.file_size())});

      m_dirContentsMap.Insert(path, i++);
   }

   return true;
}

void DirFile::End()
{
   m_dirContentsMap.Clear();
}

String DirFile::GetFilename(int i) const
{
   return m_fileDatas[i].name;
}

int DirFile::GetFileLen(int i) const
{
   return m_fileDatas[i].size;
}

bool DirFile::ReadFile(int i, void* pBuf)
{
   if (pBuf == nullptr)
      return false;

   // Просто читаем весь файл в буфер
   const String inputFilePath = m_resFileName + "/" + m_fileDatas[i].name;
   std::ifstream inputFile(inputFilePath.CStr(), std::ifstream::binary);
   if (inputFile.read((char*)pBuf, m_fileDatas[i].size))
      return true;

   return false;
}

int DirFile::Find(const String& path) const
{
   String lowerCasePath = path;
   Transform(lowerCasePath.Begin(), lowerCasePath.End(), lowerCasePath.Begin(), [](unsigned char c) { return std::tolower(c); });

   auto itr = m_dirContentsMap.Find(lowerCasePath);
   if (itr == m_dirContentsMap.CEnd()) {
      return -1;
   }

   return itr->second;
}

} // namespace BIEngine
