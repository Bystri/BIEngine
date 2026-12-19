#include "ReplicationObjectActor.h"
#include "TransformReplicationUnit.h"
#include "../ObjectReplicationProtocol.h"
#include "../../PeerText.h"
#include <string_view>

#include "../../EngineCore/GameApp.h"
#include "../../ResourceCache/XmlLoader.h"
#include "../../Actors/NetworkReplicatedComponent.h"
#include "../../Actors/TransformComponent.h"

namespace BIEngine {

SharedPtr<Actor> ReplicationObjectActor::ConstructReplicatedObject(bool isMaster)
{
   const auto& path = isMaster ? m_masterActorFilePath : m_slaveActorFilePath;
   if (path.Empty() || !ResCache::Get()->HasResource(path)) {
      return nullptr;
   }
   const auto handle = ResCache::Get()->GetHandle(path);
   if (!handle || !handle->GetExtra()) {
      Logger::WriteErrorLog("Cannot load replicated actor %s", path.CStr());
      return nullptr;
   }

   const auto data = StaticPointerCast<XmlExtraData>(handle->GetExtra());
   const auto pCreatedActor = g_pApp->m_pGameLogic->CreateActor(data->GetRootElement());
   if (!pCreatedActor) {
      return nullptr;
   }
   const auto component = pCreatedActor->GetComponent<NetworkReplicatedComponent>(NetworkReplicatedComponent::g_CompId).Lock();
   if (!component || !HasRequiredComponents(*pCreatedActor) || !pCreatedActor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock()) {
      Logger::WriteErrorLog("Missing required component in %s", path.CStr());
      g_pApp->m_pGameLogic->DestroyActor(pCreatedActor->GetId());
      return nullptr;
   }
   component->SetReplicationObject(SharedFromThis());

   return pCreatedActor;
}

void ReplicationObjectActor::DestructReplicationObject(bool isMaster)
{
   if (!isMaster) {
      BIEngine::g_pApp->m_pGameLogic->DestroyActor(GetReplicatedObject()->GetId());
   }
}

glm::vec3 ReplicationObjectActor::GetPosition() const
{
   return GetReplicatedObject()->GetComponent<BIEngine::TransformComponent>(BIEngine::TransformComponent::g_CompId).Lock()->GetPosition();
}

namespace {

struct ActorUnitFactory {
   XmlReplicationObjectActor::UnitCreator create;
   ComponentId required;
};

SharedPtr<ReplicationUnit<Actor>> CreateTransformUnit(const tinyxml2::XMLElement& config)
{
   bool interpolate = false;
   if (config.Attribute("interpolate") && config.QueryBoolAttribute("interpolate", &interpolate) != tinyxml2::XML_SUCCESS) {
      return nullptr;
   }
   return MakeShared<TransformReplicationUnit>(interpolate);
}

HashMap<String, ActorUnitFactory>& UnitFactories()
{
   static auto factories = [] {
      HashMap<String, ActorUnitFactory> result;
      result["TransformReplicationUnit"] = {CreateTransformUnit, TransformComponent::g_CompId};
      return result;
   }();
   return factories;
}

bool IsXmlPath(std::string_view path)
{
   constexpr std::string_view extension = ".xml";
   return path.size() > extension.size() && path.size() <= UINT8_MAX &&
          path.front() != '/' && path.find_first_of("\\:") == path.npos &&
          path.find('\0') == path.npos && path.find("..") == path.npos &&
          path.substr(path.size() - extension.size()) == extension;
}

// Fingerprint the ordered definition, including settings, before reading positional unit data.
uint32_t SchemaId(const tinyxml2::XMLElement& definition)
{
   constexpr uint32_t offset = 2166136261u;
   constexpr uint32_t prime = 16777619u;
   tinyxml2::XMLPrinter printer(nullptr, true);
   definition.Accept(&printer);
   uint32_t result = offset;
   for (const char ch : std::string_view(printer.CStr())) {
      result = (result ^ static_cast<uint8_t>(ch)) * prime;
   }
   return result;
}

} // namespace

bool XmlReplicationObjectActor::RegisterUnit(const String& name, UnitCreator create, const ComponentId& requiredComponent)
{
   auto& factories = UnitFactories();
   if (!create || name.Empty() || factories.Find(name) != factories.End()) {
      return false;
   }
   factories[name] = {create, requiredComponent};
   return true;
}

bool XmlReplicationObjectActor::LoadDefinition(const String& path)
{
   if (!IsXmlPath({path.Data(), path.Size()}) || !ResCache::Get()->HasResource(path)) {
      return false;
   }
   const auto handle = ResCache::Get()->GetHandle(path);
   if (!handle || !handle->GetExtra()) {
      return false;
   }
   const auto replication = StaticPointerCast<XmlExtraData>(handle->GetExtra())->GetRootElement();
   if (!replication || std::string_view(replication->Name()) != "ReplicationActor") {
      return false;
   }
   const auto server = replication->FirstChildElement("ServerActor");
   const auto client = replication->FirstChildElement("ClientActor");
   const auto units = replication->FirstChildElement("Units");
   const auto master = server ? server->Attribute("path") : nullptr;
   const auto slave = client ? client->Attribute("path") : nullptr;
   if (!master || !slave || !IsXmlPath(master) || !IsXmlPath(slave) || !units || !units->FirstChildElement()) {
      return false;
   }

   ReplicationUnitArray instances;
   auto& factories = UnitFactories();
   for (auto node = units->FirstChildElement(); node; node = node->NextSiblingElement()) {
      auto it = factories.Find(node->Name());
      if (it == factories.End() || instances.Size() >= MAX_REPLICATION_UNITS) {
         Logger::WriteErrorLog("Unknown or excess unit %s in %s", node->Name(), path.CStr());
         return false;
      }
      auto unit = it->second.create(*node);
      if (!unit) {
         return false;
      }
      if (!it->second.required.Empty()) {
         m_requiredComponents.PushBack(it->second.required);
      }
      instances.PushBack(std::move(unit));
   }

   m_definition = path;
   m_schema = SchemaId(*replication);
   m_masterActorFilePath = master;
   m_slaveActorFilePath = slave;
   SetReplicationUnits(std::move(instances));
   return true;
}

bool XmlReplicationObjectActor::HasRequiredComponents(Actor& actor) const
{
   for (const auto& id : m_requiredComponents) {
      if (!actor.GetComponent<ActorComponent>(id).Lock()) {
         return false;
      }
   }
   return true;
}

SharedPtr<Actor> XmlReplicationObjectActor::Spawn(const String& definition)
{
   // The registry creates SharedPtr<ReplicationObject>, binding SharedFromThis on the base.
   const auto object = StaticPointerCast<XmlReplicationObjectActor>(
      NetworkObjectCreationRegistry::Get().Create(sk_ClassType));
   if (!object || !object->LoadDefinition(definition)) {
      Logger::WriteErrorLog("Invalid replicated actor definition %s", definition.CStr());
      return nullptr;
   }
   ObjectReplicationCreate(object);
   return object->GetReplicatedObject();
}

void XmlReplicationObjectActor::WriteCreationData(OutputMemoryBitStream& stream) const
{
   WritePeerText(stream, m_definition);
   Serialize(stream, m_schema);
}

bool XmlReplicationObjectActor::ReadCreationData(InputMemoryBitStream& stream)
{
   String path;
   if (!ReadPeerText(stream, path)) {
      return false;
   }
   uint32_t schema = 0;
   Deserialize(stream, schema);
   return !stream.HasReadError() && LoadDefinition(path) && m_schema == schema;
}

} // namespace BIEngine
