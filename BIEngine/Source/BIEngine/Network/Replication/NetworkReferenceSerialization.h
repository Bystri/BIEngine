#pragma once

#include "../../Actors/NetworkReplicatedComponent.h"
#include "NetworkReference.h"
#include "ObjectReplicationProtocol.h"

namespace BIEngine {

inline void SerializeActorReference(OutputMemoryBitStream& stream, const SharedPtr<Actor>& actor)
{
   if (actor) {
      const auto component = actor->GetComponent<NetworkReplicatedComponent>(NetworkReplicatedComponent::g_CompId).Lock();
      if (component && component->GetReplicationObject()) {
         Serialize(stream, component->GetReplicationObject()->GetNetworkId());
         return;
      }
      Logger::WriteErrorLog("Cannot replicate reference to actor %u without a replication object", static_cast<uint32_t>(actor->GetId()));
   }
   Serialize(stream, INVALID_NETWORK_ID);
}

template<typename T>
void DeserializeReference(InputMemoryBitStream& stream, NetworkReference<T>& reference, typename NetworkReference<T>::Callback callback)
{
   NetworkId networkId = INVALID_NETWORK_ID;
   Deserialize(stream, networkId);
   if (!stream.HasReadError()) {
      auto& resolver = ObjectReplicationProtocolFollower::Get()->GetReferenceResolver();
      reference.Bind(resolver, networkId, std::move(callback));
   }
}

} // namespace BIEngine
