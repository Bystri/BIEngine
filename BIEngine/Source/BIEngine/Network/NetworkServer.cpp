#include "NetworkServer.h"
#include "PeerText.h"

namespace BIEngine {

bool NetworkServer::Init(uint16_t port, std::function<void(PeerId)>&& peerConnectedCb, std::function<void(PeerId)>&& peerDisconnectedCb)
{
   m_socket = SocketUtil::CreateUdpSocket(SocketAddressFamily::INET);
   const SocketAddress ownAddress(INADDR_ANY, port);
   m_socket->Bind(ownAddress);

   if (m_socket == nullptr) {
      return false;
   }

   if (m_socket->SetNonBlockingMode(true) != NO_ERROR) {
      return false;
   }

   m_peerConnectedCb = std::move(peerConnectedCb);
   m_peerDisconnectedCb = std::move(peerDisconnectedCb);

   Logger::WriteMsgLog("NetworkServer inited");

   return true;
}

bool NetworkServer::IsClientConnected(PeerId clientId) const
{
   return m_clientIdxToAddressMap.Find(clientId) != m_clientIdxToAddressMap.End();
}

void NetworkServer::Update(float totalTime)
{
   ReadIncomingPackets(totalTime);
   constexpr float peerTimeoutSeconds = 10.0f;
   for (auto i = m_clientIds.Size(); i > 0; --i) {
      const auto id = m_clientIds[i - 1];
      if (totalTime - m_clientIdxToAddressMap[id].lastPacketTime >= peerTimeoutSeconds) {
         DisconnectClient(id);
      }
   }
}

UniquePtr<InputMemoryBitStream> NetworkServer::ReceivePacket(PeerId clientId)
{
   if (!IsClientConnected(clientId)) {
      return nullptr;
   }

   auto& payloadPacketQueue = m_clintIdxToPayloadPacketQueueMap[clientId];
   if (payloadPacketQueue.Empty()) {
      return nullptr;
   }

   UniquePtr<InputMemoryBitStream> ret = MakeUnique<InputMemoryBitStream>(std::move(payloadPacketQueue.Front()));
   payloadPacketQueue.Pop();
   return ret;
}

bool NetworkServer::SendPacket(PeerId clientId, const OutputMemoryBitStream& outputStream)
{
   // SEE NetworkClient
   auto itr = m_clientIdxToAddressMap.Find(clientId);
   if (itr == m_clientIdxToAddressMap.End()) {
      Logger::WriteErrorLog("You are trying to send packet to unknown client with id [%u]", clientId);
      return false;
   }

   OutputMemoryBitStream packet;
   Serialize(packet, kPayloadCC);
   packet.WriteBits(outputStream.GetBufferPtr().Get(), outputStream.GetBitLength());
   SendPacketInternal(packet, itr->second.address);

   return true;
}

// ALL THE SAME
void NetworkServer::SendPacketInternal(const OutputMemoryBitStream& outputStream, const SocketAddress& fromAddress)
{
   m_socket->SendTo(outputStream.GetBufferPtr().Get(), outputStream.GetByteLength(), fromAddress);
}

// ALL THE SAME
void NetworkServer::ReadIncomingPackets(float totalTime)
{
   SocketAddress fromAddress;

   int receivedPackedCount = 0;

   while (receivedPackedCount < MAX_PACKETS_PER_FRAME_COUNT) {
      constexpr int packetSize = 1500;
      SharedPtr<char> segment(static_cast<char*>(std::malloc(packetSize)), std::free);
      InputMemoryBitStream inputStream(segment, packetSize * 8);

      int readByteCount = m_socket->ReceiveFrom(segment.Get(), packetSize, fromAddress);
      if (readByteCount == 0) {
         // nothing to read
         break;
      } else if (readByteCount < 0) {
         // Winsock does not identify a UDP peer reliably on a failed receive.
         break;
      } else if (readByteCount > 0) {
         inputStream.ResetToCapacity(readByteCount);
         ++receivedPackedCount;

         ProcessPacket(inputStream, fromAddress, totalTime);
      }
   }
}

void NetworkServer::ProcessPacket(InputMemoryBitStream& inputStream, const SocketAddress& fromAddress, float totalTime)
{
   // try to get the client proxy for this address
   // pass this to the client proxy to process
   auto it = m_addressToClientMap.Find(fromAddress);
   if (it == m_addressToClientMap.End()) {
      // didn't find one? it's a new cilent..is the a HELO? if so, create a client proxy...
      HandlePacketFromNewClient(inputStream, fromAddress, totalTime);
   } else {
      m_clientIdxToAddressMap[it->second].lastPacketTime = totalTime;
      ProcessPacket((*it).second, inputStream);
   }
}

void NetworkServer::ProcessPacket(PeerId clientId, InputMemoryBitStream& inputStream)
{
   uint32_t packetType;
   BIEngine::Deserialize(inputStream, packetType);
   switch (packetType) {
      case kHelloCC:
         // need to resend welcome. to be extra safe we should check the name is the one we expect from this address,
         // otherwise something weird is going on...
         SendWelcomePacket(clientId);
         break;
      case kPayloadCC:
         m_clintIdxToPayloadPacketQueueMap[clientId].Push(inputStream);
         break;
      default:
         BIEngine::Logger::WriteErrorLog("Unknown packet type received");
         break;
   }
}

void NetworkServer::SendWelcomePacket(PeerId clientId)
{
   OutputMemoryBitStream welcomePacket;

   Serialize(welcomePacket, kWelcomeCC);
   Serialize(welcomePacket, clientId);

   Logger::WriteMsgLog("Server Welcoming, new client with id %d", clientId);

   SendPacketInternal(welcomePacket, m_clientIdxToAddressMap[clientId].address);
}

void NetworkServer::HandlePacketFromNewClient(InputMemoryBitStream& inputStream, const SocketAddress& fromAddress, float totalTime)
{
   // read the beginning- is it a hello?
   uint32_t packetType;
   Deserialize(inputStream, packetType);

   if (packetType == kHelloCC) {
      m_addressToClientMap[fromAddress] = m_nextClientId;
      m_clientIdxToAddressMap.Insert(m_nextClientId, ClientEndpoint{fromAddress, totalTime});
      m_clientIds.PushBack(m_nextClientId);

      // and welcome the client...
      SendWelcomePacket(m_nextClientId);

      m_peerConnectedCb(m_nextClientId);

      ++m_nextClientId;

   } else {
      // bad incoming packet from unknown client- we're under attack!!
      Logger::WriteErrorLog("Bad incoming packet from unknown client");
   }
}

bool NetworkServer::Kick(PeerId id, const String& reason)
{
   auto it = m_clientIdxToAddressMap.Find(id);
   if (it == m_clientIdxToAddressMap.End()) {
      return false;
   }
   OutputMemoryBitStream packet;
   Serialize(packet, kKickCC);
   Serialize(packet, id);
   WritePeerText(packet, reason);
   SendPacketInternal(packet, it->second.address);
   DisconnectClient(id);
   return true;
}

void NetworkServer::DisconnectClient(PeerId disconnectedClient)
{
   m_addressToClientMap.Erase(m_clientIdxToAddressMap[disconnectedClient].address);
   m_clientIdxToAddressMap.Erase(disconnectedClient);
   m_clintIdxToPayloadPacketQueueMap.Erase(disconnectedClient);
   m_clientIds.Erase(Find(m_clientIds.Begin(), m_clientIds.End(), disconnectedClient));

   m_peerDisconnectedCb(disconnectedClient);
}

} // namespace BIEngine
