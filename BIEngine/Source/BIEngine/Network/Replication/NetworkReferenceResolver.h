#pragma once

#include <functional>
#include "ObjectReplication.h"
#include "../../Utilities/LinkingContext.h"

namespace BIEngine {

using NetworkId = uint32_t;
inline constexpr NetworkId INVALID_NETWORK_ID = UINT32_MAX;

class NetworkReferenceResolver {
public:
   using ObjectPtr = SharedPtr<ReplicationObject>;
   using ResolveCallback = std::function<void(ObjectPtr)>;
   using SubscriptionId = uint64_t;
   static constexpr SubscriptionId InvalidSubscription = 0;

   NetworkReferenceResolver() = default;
   NetworkReferenceResolver(const NetworkReferenceResolver&) = delete;
   NetworkReferenceResolver& operator=(const NetworkReferenceResolver&) = delete;
   ~NetworkReferenceResolver();

   // Runs synchronously for a ready object, then on each change in availability.
   // A missing object stays pending; destruction delivers nullptr without cancelling.
   SubscriptionId Subscribe(NetworkId networkId, ResolveCallback callback);
   void Unsubscribe(SubscriptionId id);

   ObjectPtr GetObject(NetworkId networkId) { return m_objects.GetObj(networkId); }
   void OnObjectCreated(NetworkId networkId, ObjectPtr object);
   void OnObjectDestroyed(NetworkId networkId);
   void Clear();

private:
   template<typename T>
   friend class NetworkReference;

   struct Subscription {
      NetworkReferenceResolver* resolver;
      NetworkId networkId;
      SubscriptionId id;
      ResolveCallback callback;
   };

   SharedPtr<Subscription> Register(NetworkId networkId, ResolveCallback callback);
   void Notify(NetworkId networkId, ObjectPtr object);

   LinkingContext<ReplicationObject> m_objects;
   HashMap<NetworkId, DynamicArray<SubscriptionId>> m_listeners;
   HashMap<SubscriptionId, SharedPtr<Subscription>> m_subscriptions;
   SubscriptionId m_nextId = InvalidSubscription + 1;
   bool m_clearing = false;
};

} // namespace BIEngine
