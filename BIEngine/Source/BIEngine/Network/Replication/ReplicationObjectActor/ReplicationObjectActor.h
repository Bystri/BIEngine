#pragma once

#include "../ObjectReplication.h"
#include "../../Actors/Actor.h"

namespace BIEngine {

class ReplicationObjectActor : public ReplicationObjectT<Actor> {
public:
   ReplicationObjectActor(
      const String& masterActorFilePath,
      const String& slaveActorFilePath,
      ReplicationUnitArray replicationUnits)
      : ReplicationObjectT<Actor>(std::move(replicationUnits)),
        m_masterActorFilePath(masterActorFilePath),
        m_slaveActorFilePath(slaveActorFilePath)
   {
   }

   virtual SharedPtr<Actor> ConstructReplicatedObject(bool isMaster) override;
   virtual void DestructReplicationObject(bool isMaster) override;

   virtual bool IsUseRelevancy() const override { return true; }

   virtual glm::vec3 GetPosition() const override;

protected:
   virtual bool HasRequiredComponents(Actor&) const { return true; }
   String m_masterActorFilePath;
   String m_slaveActorFilePath;
};

// One wire class for all XML definitions. C++ actor subclasses retain their own wire IDs.
class XmlReplicationObjectActor final : public ReplicationObjectActor {
public:
   CLASS_IDENTIFICATION('ACTR')

   using UnitCreator = SharedPtr<ReplicationUnit<Actor>> (*)(const tinyxml2::XMLElement&);
   static bool RegisterUnit(const String& name, UnitCreator create, const ComponentId& requiredComponent = {});

   template<class Unit>
   static bool RegisterUnit(const String& name, const ComponentId& requiredComponent = {})
   {
      return RegisterUnit(name, [](const tinyxml2::XMLElement&) -> SharedPtr<ReplicationUnit<Actor>> {
         return MakeShared<Unit>();
      }, requiredComponent);
   }

   XmlReplicationObjectActor() : ReplicationObjectActor({}, {}, {}) {}
   static SharedPtr<Actor> Spawn(const String& definition);

   void WriteCreationData(OutputMemoryBitStream& stream) const override;
   bool ReadCreationData(InputMemoryBitStream& stream) override;

private:
   bool LoadDefinition(const String& path);
   bool HasRequiredComponents(Actor& actor) const override;

   String m_definition;
   uint32_t m_schema = 0;
   DynamicArray<ComponentId> m_requiredComponents;
};

} // namespace BIEngine
