#include "NetworkProtocolsManager.h"

#include "NetworkProtocol.h"

namespace BIEngine {

void NetworkProtocolsManager::AddProtocol(SharedPtr<NetworkProtocol> pNetworkProtocol)
{
   for (const auto& entry : m_networkProtocols) {
      if (entry.protocol->GetType() == pNetworkProtocol->GetType()) {
         Assert(false, "Duplicate network protocol type");
         return;
      }
   }
   m_networkProtocols.PushBack(Entry{pNetworkProtocol, {}});
}

bool NetworkProtocolsManager::Entry::Enable(PeerId peerId)
{
   if (!peers.Insert(peerId).second) {
      return false;
   }
   protocol->RegisterPeer(peerId);
   return true;
}

bool NetworkProtocolsManager::Entry::Disable(PeerId peerId)
{
   if (peers.Erase(peerId) == 0) {
      return false;
   }
   protocol->UnregisterPeer(peerId);
   return true;
}

bool NetworkProtocolsManager::EnableProtocol(PeerId peerId, NetworkProtocolType type)
{
   for (auto& entry : m_networkProtocols) {
      if (entry.protocol->GetType() == type) {
         return entry.Enable(peerId);
      }
   }
   return false;
}

bool NetworkProtocolsManager::DisableProtocol(PeerId peerId, NetworkProtocolType type)
{
   for (auto& entry : m_networkProtocols) {
      if (entry.protocol->GetType() == type) {
         return entry.Disable(peerId);
      }
   }
   return false;
}

bool NetworkProtocolsManager::IsProtocolEnabled(PeerId peerId, NetworkProtocolType type) const
{
   for (const auto& entry : m_networkProtocols) {
      if (entry.protocol->GetType() == type) {
         return entry.IsEnabled(peerId);
      }
   }
   return false;
}

void NetworkProtocolsManager::EnableAllProtocols(PeerId peerId)
{
   for (auto& entry : m_networkProtocols) {
      entry.Enable(peerId);
   }
}

void NetworkProtocolsManager::UnregisterPeer(PeerId peerId)
{
   for (auto& entry : m_networkProtocols) {
      entry.Disable(peerId);
   }
}

void NetworkProtocolsManager::ReceiveMessage(PeerId peerId, NetworkProtocolType type, InputMemoryBitStream& stream)
{
   for (auto& entry : m_networkProtocols) {
      if (entry.protocol->GetType() == type && entry.IsEnabled(peerId)) {
         entry.protocol->ReceiveMessage(peerId, stream);
         return;
      }
   }
}

void NetworkProtocolsManager::OnBeforePacketsSend(NetworkMessagesManager* pNetworkMessagesManager)
{
   for (auto& entry : m_networkProtocols) {
      entry.protocol->OnBeforePacketsSend(pNetworkMessagesManager);
   }
}

} // namespace BIEngine
