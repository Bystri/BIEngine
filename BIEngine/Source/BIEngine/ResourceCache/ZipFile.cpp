#include "ZipFile.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <zlib.h>
#include "ResourceKey.h"
#include "../StdLib/DynamicArray.h"
#include "../StdLib/HashMap.h"
#include "../Utilities/Logger.h"

// Загрузчик ZIP-архивов. Оригинальный код пренадлежит Javier Arevalo.
// https://www.flipcode.com/archives/Zip_File_Loader.shtml

namespace BIEngine {

namespace {
using dword = uint32_t;
using word = uint16_t;

#pragma pack(push, 1)

struct TZipLocalHeader {
   enum {
      SIGNATURE = 0x04034b50,
   };

   dword sig;
   word version;
   word flag;
   word compression; // Z_NO_COMPRESSION or Z_DEFLATED
   word modTime;
   word modDate;
   dword crc32;
   dword cSize;
   dword ucSize;
   word fnameLen; // Filename string follows header.
   word xtraLen;  // Extra field follows filename.
};

struct TZipDirHeader {
   enum {
      SIGNATURE = 0x06054b50
   };

   dword sig;
   word nDisk;
   word nStartDisk;
   word nDirEntries;
   word totalDirEntries;
   dword dirSize;
   dword dirOffset;
   word cmntLen;
};

struct TZipDirFileHeader {
   enum {
      SIGNATURE = 0x02014b50
   };

   dword sig;
   word verMade;
   word verNeeded;
   word flag;
   word compression; // COMP_xxxx
   word modTime;
   word modDate;
   dword crc32;
   dword cSize;   // Compressed size
   dword ucSize;  // Uncompressed size
   word fnameLen; // Filename string follows header.
   word xtraLen;  // Extra field follows filename.
   word cmntLen;  // Comment field follows extra field.
   word diskStart;
   word intAttr;
   dword extAttr;
   dword hdrOffset;
};
#pragma pack(pop)

bool ReadDirectoryHeader(std::ifstream& input, TZipDirHeader& header)
{
   // A ZIP comment can follow the end-of-central-directory record.
   constexpr int64_t MaxTail = sizeof(header) + (std::numeric_limits<uint16_t>::max)();
   input.seekg(0, std::ios::end);
   const int64_t size = input.tellg();
   if (size < static_cast<int64_t>(sizeof(header))) {
      return false;
   }
   const auto length = size < MaxTail ? size : MaxTail;
   UniquePtr<char[]> tail(new char[length]);
   input.seekg(size - length);
   if (!input.read(tail.Get(), length)) {
      return false;
   }
   for (int64_t pos = length - static_cast<int64_t>(sizeof(header)); pos >= 0; --pos) {
      std::memcpy(&header, tail.Get() + pos, sizeof(header));
      if (header.sig == TZipDirHeader::SIGNATURE && pos + static_cast<int64_t>(sizeof(header)) + header.cmntLen == length &&
          static_cast<int64_t>(header.dirOffset) + header.dirSize == size - length + pos) {
         return !header.nDisk && !header.nStartDisk && header.nDirEntries == header.totalDirEntries;
      }
   }
   return false;
}
} // namespace

struct ZipFile::Archive {
   struct Entry {
      String name;
      TZipDirFileHeader header;
   };

   std::ifstream file;
   uint32_t directoryOffset = 0;
   DynamicArray<Entry> entries;
   HashMap<String, int32_t> index;
};

ZipFile::ZipFile() = default;
ZipFile::~ZipFile() = default;

bool ZipFile::Init(const String& path)
{
   End();
   auto archive = MakeUnique<Archive>();
   auto& input = archive->file;
   input.open(std::filesystem::u8path(path.CStr()), std::ios::binary);
   TZipDirHeader directory{};
   if (!input || !ReadDirectoryHeader(input, directory)) {
      return false;
   }
   archive->directoryOffset = directory.dirOffset;
   input.seekg(directory.dirOffset);
   uint32_t remaining = directory.dirSize;
   constexpr uint16_t Encrypted = 1;
   constexpr auto MaxSize = (std::numeric_limits<int32_t>::max)();
   for (uint32_t i = 0; i < directory.nDirEntries; ++i) {
      TZipDirFileHeader header{};
      if (remaining < sizeof(header) || !input.read(reinterpret_cast<char*>(&header), sizeof(header)) ||
          header.sig != TZipDirFileHeader::SIGNATURE || !header.fnameLen || header.diskStart ||
          (header.flag & Encrypted) || header.ucSize >= MaxSize ||
          (header.compression != Z_NO_COMPRESSION && header.compression != Z_DEFLATED)) {
         return false;
      }
      const uint32_t recordSize = sizeof(header) + header.fnameLen + header.xtraLen + header.cmntLen;
      if (recordSize > remaining || header.hdrOffset + sizeof(TZipLocalHeader) + header.cSize > directory.dirOffset) {
         return false;
      }
      remaining -= recordSize;
      String name(header.fnameLen);
      if (!input.read(name.Data(), header.fnameLen) || name.Find('\0') != String::NPos ||
          !input.seekg(header.xtraLen + header.cmntLen, std::ios::cur)) {
         return false;
      }
      const auto key = ResourceKey(name);
      if (key.Back() == '/') {
         continue;
      }
      if (!archive->index.Insert(key, static_cast<int32_t>(archive->entries.Size())).second) {
         Logger::WriteErrorLog("Duplicate asset '%s' in '%s'", key.CStr(), path.CStr());
         return false;
      }
      archive->entries.PushBack({key, header});
   }
   m_archive = std::move(archive);
   return true;
}

void ZipFile::End()
{
   m_archive.Reset(nullptr);
}

int32_t ZipFile::GetNumFiles() const
{
   return m_archive ? static_cast<int32_t>(m_archive->entries.Size()) : 0;
}

String ZipFile::GetFilename(int32_t index) const
{
   return m_archive->entries[index].name;
}

int32_t ZipFile::GetFileLen(int32_t index) const
{
   return static_cast<int32_t>(m_archive->entries[index].header.ucSize);
}

bool ZipFile::ReadFile(int32_t index, void* buffer)
{
   if (!buffer || index < 0 || index >= GetNumFiles()) {
      return false;
   }
   const auto& entry = m_archive->entries[index];
   const auto& header = entry.header;
   auto& input = m_archive->file;
   input.clear();
   input.seekg(header.hdrOffset);
   TZipLocalHeader local{};
   if (!input.read(reinterpret_cast<char*>(&local), sizeof(local)) || local.sig != TZipLocalHeader::SIGNATURE ||
       local.compression != header.compression || local.flag != header.flag) {
      return false;
   }

   // With a data descriptor the local sizes can be zero. Use the central directory.
   const uint64_t offset = header.hdrOffset + sizeof(local) + local.fnameLen + local.xtraLen;
   if (offset + header.cSize > m_archive->directoryOffset || !input.seekg(offset)) {
      return false;
   }
   if (header.compression == Z_NO_COMPRESSION) {
      if (header.cSize != header.ucSize || !input.read(static_cast<char*>(buffer), header.ucSize)) {
         return false;
      }
   } else {
      UniquePtr<Bytef[]> compressed(new Bytef[header.cSize]);
      if (!input.read(reinterpret_cast<char*>(compressed.Get()), header.cSize)) {
         return false;
      }
      z_stream stream{};
      stream.next_in = compressed.Get();
      stream.avail_in = header.cSize;
      Bytef emptyOutput{};
      stream.next_out = header.ucSize ? static_cast<Bytef*>(buffer) : &emptyOutput;
      stream.avail_out = header.ucSize ? header.ucSize : sizeof(emptyOutput);
      if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
         return false;
      }
      const auto status = inflate(&stream, Z_FINISH);
      inflateEnd(&stream);
      if (status != Z_STREAM_END || stream.total_out != header.ucSize || stream.total_in != header.cSize) {
         return false;
      }
   }
   return crc32(0, static_cast<const Bytef*>(buffer), header.ucSize) == header.crc32;
}

int32_t ZipFile::Find(const String& path) const
{
   if (!m_archive) {
      return -1;
   }
   auto it = m_archive->index.Find(ResourceKey(path));
   return it == m_archive->index.End() ? -1 : it->second;
}

} // namespace BIEngine
