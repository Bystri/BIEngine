#include "NetworkReferenceResolver.h"

namespace BIEngine {

NetworkReferenceResolver::~NetworkReferenceResolver()
{
   Clear();
}

SharedPtr<NetworkReferenceResolver::Subscription> NetworkReferenceResolver::Register(NetworkId networkId, ResolveCallback callback)
{
   if (m_clearing || networkId == INVALID_NETWORK_ID || !callback) {
      return nullptr;
   }

   const auto id = m_nextId++;
   auto subscription = MakeShared<Subscription>(Subscription{this, networkId, id, std::move(callback)});
   m_subscriptions.Insert(id, subscription);
   m_listeners[networkId].PushBack(id);
   return subscription;
}

NetworkReferenceResolver::SubscriptionId NetworkReferenceResolver::Subscribe(NetworkId networkId, ResolveCallback callback)
{
   const auto subscription = Register(networkId, std::move(callback));
   if (!subscription) {
      return InvalidSubscription;
   }
   if (auto object = GetObject(networkId)) {
      subscription->callback(object);
   }
   return subscription->id;
}

void NetworkReferenceResolver::Unsubscribe(SubscriptionId id)
{
   auto it = m_subscriptions.Find(id);
   if (it == m_subscriptions.End()) {
      return;
   }

   const auto subscription = it->second;
   subscription->resolver = nullptr;
   m_subscriptions.Erase(id);
   auto& listeners = m_listeners[subscription->networkId];
   for (auto listener = listeners.Begin(); listener != listeners.End(); ++listener) {
      if (*listener == id) {
         listeners.Erase(listener);
         break;
      }
   }
   if (listeners.Empty()) {
      m_listeners.Erase(subscription->networkId);
   }
}

void NetworkReferenceResolver::Notify(NetworkId networkId, ObjectPtr object)
{
   auto it = m_listeners.Find(networkId);
   if (it == m_listeners.End()) {
      return;
   }

   // A callback may cancel itself, remove a later listener or add a new one.
   const auto ids = it->second;
   for (const auto id : ids) {
      auto listener = m_subscriptions.Find(id);
      if (listener != m_subscriptions.End()) {
         const auto subscription = listener->second;
         subscription->callback(object);
      }
   }
}

void NetworkReferenceResolver::OnObjectCreated(NetworkId networkId, ObjectPtr object)
{
   if (m_clearing || networkId == INVALID_NETWORK_ID || !object || GetObject(networkId)) {
      return;
   }
   m_objects.AddObj(object, networkId);
   Notify(networkId, object);
}

void NetworkReferenceResolver::OnObjectDestroyed(NetworkId networkId)
{
   if (auto object = GetObject(networkId)) {
      m_objects.RemoveObj(object);
      Notify(networkId, nullptr);
   }
}

void NetworkReferenceResolver::Clear()
{
   if (m_clearing) {
      return;
   }
   m_clearing = true;
   DynamicArray<NetworkId> ready;
   for (const auto& entry : m_listeners) {
      if (GetObject(entry.first)) {
         ready.PushBack(entry.first);
      }
   }
   for (const auto id : ready) {
      OnObjectDestroyed(id);
   }
   for (auto& entry : m_subscriptions) {
      entry.second->resolver = nullptr;
   }
   m_subscriptions.Clear();
   m_listeners.Clear();
   m_objects.Clear();
   m_clearing = false;
}

} // namespace BIEngine
