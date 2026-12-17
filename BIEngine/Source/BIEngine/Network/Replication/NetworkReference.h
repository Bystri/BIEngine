#pragma once

#include "NetworkReferenceResolver.h"

namespace BIEngine {

// Owned by the replication unit. The resolver never owns the referenced gameplay object through this binding.
template<typename T>
class NetworkReference {
public:
   using Callback = std::function<void(SharedPtr<T>)>;

   NetworkReference() = default;
   NetworkReference(const NetworkReference&) = delete;
   NetworkReference& operator=(const NetworkReference&) = delete;
   ~NetworkReference() { Reset(); }

   void Bind(NetworkReferenceResolver& resolver, NetworkId networkId, Callback callback)
   {
      if (!callback) {
         Reset();
         return;
      }
      const auto previous = m_subscription.Lock();
      if (previous && previous->resolver == &resolver && previous->networkId == networkId) {
         return;
      }

      const bool wasResolved = IsResolved();
      Reset();
      if (networkId == INVALID_NETWORK_ID) {
         callback(nullptr);
         return;
      }

      // Install the handle before invoking user code: even the first callback can reset the binding.
      const auto subscription = resolver.Register(networkId, [this, callback = std::move(callback)](SharedPtr<ReplicationObject> object) {
         SharedPtr<T> target;
         if (object) {
            const auto typed = DynamicPointerCast<ReplicationObjectT<T>>(object);
            if (typed) {
               target = typed->GetReplicatedObject();
            } else {
               Logger::WriteErrorLog("Unexpected replication type for network reference %u", object->GetNetworkId());
            }
         }
         if (target) {
            m_object = target;
         } else {
            m_object.Reset();
         }
         callback(target);
      });
      if (!subscription) {
         return;
      }
      m_subscription = subscription;
      const auto object = resolver.GetObject(networkId);
      if (object || wasResolved) {
         subscription->callback(object);
      }
   }

   void Reset()
   {
      const auto subscription = m_subscription.Lock();
      m_subscription.Reset();
      m_object.Reset();
      if (subscription && subscription->resolver) {
         subscription->resolver->Unsubscribe(subscription->id);
      }
   }

   SharedPtr<T> Get() const { return m_object.Lock(); }
   bool IsResolved() const { return !m_object.Expired(); }
   bool IsNull() const { return m_subscription.Expired(); }
   bool IsPending() const { return !IsNull() && !IsResolved(); }

private:
   WeakPtr<NetworkReferenceResolver::Subscription> m_subscription;
   WeakPtr<T> m_object;
};

} // namespace BIEngine
