#pragma once

#include "Serialization.h"

namespace BIEngine {

// Short text fields with a one-byte length prefix.
inline void WritePeerText(OutputMemoryBitStream& stream, const String& text)
{
   const auto length = text.Size() <= UINT8_MAX ? static_cast<uint8_t>(text.Size()) : uint8_t{};
   Serialize(stream, length);
   if (length) {
      stream.WriteBytes(text.Data(), length);
   }
}

inline bool ReadPeerText(InputMemoryBitStream& stream, String& text)
{
   uint8_t length = 0;
   Deserialize(stream, length);
   if (stream.HasReadError()) {
      return false;
   }
   text.Resize(length);
   if (length) {
      stream.ReadBytes(text.Data(), length);
   }
   return !stream.HasReadError();
}

} // namespace BIEngine
