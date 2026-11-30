#include "ResCache.h"

#include <iostream>
#include <cctype>

#include "../StdLib/Assert.h"
#include "../StdLib/Algorithm.h"
#include "../Utilities/String.h"
#include "../Utilities/Logger.h"

namespace BIEngine {

ResCache* ResCache::s_pSingleton = nullptr;

bool ResCache::Create(const unsigned int sizeInMb, SharedPtr<IResourceFile> pFile)
{
   if (s_pSingleton) {
      Logger::WriteLog(Logger::LogType::ERROR, "Overwriting ResCache singleton");
      delete s_pSingleton;
      s_pSingleton = nullptr;
   }

   s_pSingleton = new ResCache(sizeInMb, pFile);
   if (s_pSingleton)
      return s_pSingleton->Init();

   return false;
}

void ResCache::Destroy()
{
   if (s_pSingleton) {
      delete s_pSingleton;
      s_pSingleton = nullptr;
   }
}

ResCache* ResCache::Get()
{
   Assert(s_pSingleton, "Call ResCache::Create before ResCache::Get!");
   return s_pSingleton;
}

/***ResourceZipFile***/
ResourceZipFile::~ResourceZipFile()
{
   if (m_pZipFile) {
      delete m_pZipFile;
      m_pZipFile = nullptr;
   }
}

bool ResourceZipFile::Open()
{
   m_pZipFile = new ZipFile;
   if (m_pZipFile)
      return m_pZipFile->Init(m_resFileName.CStr());

   return false;
}

int ResourceZipFile::GetRawResourceSize(const String& resName)
{
   int resourceNum = m_pZipFile->Find(resName.CStr());
   if (resourceNum == -1)
      return -1;

   return m_pZipFile->GetFileLen(resourceNum);
}

int ResourceZipFile::GetRawResource(const String& resName, char* pBuffer)
{
   int size = 0;
   int resourceNum = m_pZipFile->Find(resName.CStr());
   if (resourceNum != -1) {
      size = m_pZipFile->GetFileLen(resourceNum);
      m_pZipFile->ReadFile(resourceNum, pBuffer);
   }
   return size;
}

int ResourceZipFile::GetNumResources() const
{
   return (m_pZipFile == nullptr) ? 0 : m_pZipFile->GetNumFiles();
}

String ResourceZipFile::GetResourceName(int num) const
{
   String resName = "";
   if (m_pZipFile != nullptr && num >= 0 && num < m_pZipFile->GetNumFiles()) {
      resName = m_pZipFile->GetFilename(num);
   }
   return resName;
}

/***ResourceDirFile***/
ResourceDirFile::~ResourceDirFile()
{
}

bool ResourceDirFile::Open()
{
   m_pDirFile = new DirFile;
   if (m_pDirFile)
      return m_pDirFile->Init(m_resFileName.CStr());

   return false;
}

int ResourceDirFile::GetRawResourceSize(const String& resName)
{
   int resourceNum = m_pDirFile->Find(resName.CStr());
   if (resourceNum == -1)
      return -1;

   return m_pDirFile->GetFileLen(resourceNum);
}

int ResourceDirFile::GetRawResource(const String& resName, char* pBuffer)
{
   int size = 0;
   int resourceNum = m_pDirFile->Find(resName.CStr());
   if (resourceNum != -1) {
      size = m_pDirFile->GetFileLen(resourceNum);
      m_pDirFile->ReadFile(resourceNum, pBuffer);
   }
   return size;
}

int ResourceDirFile::GetNumResources() const
{
   return (m_pDirFile == nullptr) ? 0 : m_pDirFile->GetNumFiles();
}

String ResourceDirFile::GetResourceName(int num) const
{
   String resName = "";
   if (m_pDirFile != nullptr && num >= 0 && num < m_pDirFile->GetNumFiles()) {
      resName = m_pDirFile->GetFilename(num);
   }
   return resName;
}

/***ResHandle***/
ResHandle::ResHandle(const String& resName, char* pBuffer, unsigned int size, ResCache* pResCache)
   : m_resName(resName), m_pBuffer(pBuffer), m_size(size), m_pExtra(nullptr), m_pResCache(pResCache)
{
}

ResHandle::~ResHandle()
{
   if (m_pBuffer) {
      delete[] m_pBuffer;
      m_pBuffer = nullptr;
   }

   // Явно уменьшает значение использованной памяти в кэше
   m_pResCache->MemoryHasBeenFreed(m_size);
}

ResCache::ResCache(const unsigned int sizeInMb, SharedPtr<IResourceFile> resFile)
   : m_cacheSize(sizeInMb * 1024 * 1024), m_allocated(0), m_pFile(resFile)
{
}

ResCache::~ResCache()
{
   while (!m_lru.Empty()) {
      FreeOneResource();
   }
}

bool ResCache::Init()
{
   bool retValue = false;
   if (m_pFile->Open()) {
      RegisterLoader(MakeShared<DefaultResourceLoader>());
      retValue = true;
   }
   return retValue;
}

void ResCache::RegisterLoader(SharedPtr<IResourceLoader> pLoader)
{
   m_resourceLoaders.PushFront(pLoader);
}

SharedPtr<ResHandle> ResCache::GetHandle(const String& resName)
{
   SharedPtr<ResHandle> pHandle(Find(resName));
   if (pHandle == nullptr) {
      pHandle = Load(resName);
   } else {
      Update(pHandle);
   }
   return pHandle;
}

DynamicArray<String> ResCache::Match(const String& pattern)
{
   DynamicArray<String> matchingNames;
   if (m_pFile == nullptr)
      return matchingNames;

   int numFiles = m_pFile->GetNumResources();
   for (int i = 0; i < numFiles; ++i) {
      String name = m_pFile->GetResourceName(i);
      Transform(name.Begin(), name.End(), name.Begin(), (int (*)(int))std::tolower);
      if (WildcardMatch(pattern.CStr(), name.CStr())) {
         matchingNames.PushBack(name);
      }
   }
   return matchingNames;
}

SharedPtr<ResHandle> ResCache::Load(const String& resName)
{
   SharedPtr<IResourceLoader> pLoader;
   SharedPtr<ResHandle> pHandle;

   for (auto& pTestLoader : m_resourceLoaders) {
      if (WildcardMatch(pTestLoader->GetPattern().CStr(), resName.CStr())) {
         pLoader = pTestLoader;
         break;
      }
   }

   if (!pLoader) {
      Assert(false, "Default resource loader not found!");
      return pHandle;
   }

   int rawSize = m_pFile->GetRawResourceSize(resName);
   if (rawSize < 0) {
      Assert(false, "Resource size returned -1 - Resource not found");
      return nullptr;
   }

   int allocSize = rawSize + ((pLoader->AddNullZero()) ? (1) : (0));

   // Если мы используем сырой файл, то он сразу занимает место в кэше. Если нет, то мы сначала выделяем под файл временную память, чтобы использовать ее для инициализации ресурса
   char* pRawBuffer = pLoader->UseRawFile() ? Allocate(allocSize) : new char[allocSize]();

   if (pRawBuffer == nullptr || m_pFile->GetRawResource(resName, pRawBuffer) == 0) {
      // Место под ресурс не может быть выделено!
      return nullptr;
   }

   char* pBuffer = nullptr;
   unsigned int size = 0;

   if (pLoader->UseRawFile()) {
      // Если мы можем использовать сырой файл как ресурс, то мы попросту создает на его основе держатель ресурса и возвращаем его
      pBuffer = pRawBuffer;
      pHandle = SharedPtr<ResHandle>(new ResHandle(resName, pBuffer, rawSize, this));
   } else {
      size = pLoader->GetLoadedResourceSize(pRawBuffer, rawSize);
      pBuffer = Allocate(size);
      if (pRawBuffer == nullptr || pBuffer == nullptr) {
         // Место под ресурс не может быть выделено!
         return SharedPtr<ResHandle>();
      }
      pHandle = SharedPtr<ResHandle>(new ResHandle(resName, pBuffer, size, this));

      // Используем ранее загруженный сырой файл, чтобы на его основе инициализировать ресурс и поместить указатель на инициализированную память в buffer
      bool success = pLoader->LoadResource(pRawBuffer, rawSize, pHandle);

      if (pLoader->DiscardRawBufferAfterLoad()) {
         if (pRawBuffer) {
            delete[] pRawBuffer;
            pRawBuffer = nullptr;
         }
      }

      if (!success) {
         // Место под ресурс не может быть выделено!
         return SharedPtr<ResHandle>();
      }
   }

   // Обновляем LRU кэш
   if (pHandle) {
      m_lru.PushFront(pHandle);
      m_resources[resName] = pHandle;
   }

   return pHandle;
}

SharedPtr<ResHandle> ResCache::Find(const String& resName)
{
   auto itr = m_resources.Find(resName);
   if (itr == m_resources.End()) {
      return SharedPtr<ResHandle>();
   }

   return itr->second;
}

void ResCache::Update(SharedPtr<ResHandle> pHandle)
{
   m_lru.Remove(pHandle);
   m_lru.PushFront(pHandle);
}

char* ResCache::Allocate(unsigned int size)
{
   if (!MakeRoom(size))
      return nullptr;

   char* pMem = new char[size];
   if (pMem)
      m_allocated += size;

   return pMem;
}

void ResCache::FreeOneResource()
{
   m_resources.Erase(m_lru.Back()->GetName());
   m_lru.PopBack();
   // Мы не уменьшает значение использованной памяти, так как кто-то еще может использовать ресурс.
   // Память освободится тогда, когда умный указатель на держатель ресурса вызовет деструктор
}

bool ResCache::MakeRoom(unsigned int size)
{
   if (size > m_cacheSize) {
      return false;
   }

   while (size > (m_cacheSize - m_allocated)) {
      // Может быть такое, что список задейтсовванных ресурсов пуст, а память не освободилась.
      // Это происходит из-за того, что ресурс еще кем-то используется и память не может быть освобождена
      if (m_lru.Empty()) {
         return false;
      }

      FreeOneResource();
   }

   return true;
}

void ResCache::Free(SharedPtr<ResHandle> pGonner)
{
   m_lru.Remove(pGonner);
   m_resources.Erase(pGonner->GetName());
   // Мы не уменьшает значение использованной памяти, так как кто-то еще может использовать ресурс.
   // Память освободится тогда, когда умный указатель на держатель ресурса вызовет деструктор
}

void ResCache::MemoryHasBeenFreed(unsigned int size)
{
   m_allocated -= size;
}

} // namespace BIEngine
