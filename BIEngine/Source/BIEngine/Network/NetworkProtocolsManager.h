#pragma once

#include "NetworkProtocol.h"
#include "../StdLib/HashSet.h"

namespace BIEngine {

class NetworkProtocolsManager {
public:
   void AddProtocol(SharedPtr<NetworkProtocol> pNetworkProtocol);

   bool EnableProtocol(PeerId peerId, NetworkProtocolType type);
   bool DisableProtocol(PeerId peerId, NetworkProtocolType type);
   bool IsProtocolEnabled(PeerId peerId, NetworkProtocolType type) const;
   void EnableAllProtocols(PeerId peerId);
   void UnregisterPeer(PeerId peerId);

   void ReceiveMessage(PeerId peerId, NetworkProtocolType type, InputMemoryBitStream& stream);
   void OnBeforePacketsSend(NetworkMessagesManager* pNetworkMessagesManager);

private:
   struct Entry {
      SharedPtr<NetworkProtocol> protocol;
      HashSet<PeerId> peers;

      bool Enable(PeerId peerId);
      bool Disable(PeerId peerId);
      bool IsEnabled(PeerId peerId) const { return peers.Find(peerId) != peers.End(); }
   };

   DynamicArray<Entry> m_networkProtocols;
};

} // namespace BIEngine
