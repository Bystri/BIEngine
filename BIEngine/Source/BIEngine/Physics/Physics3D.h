#pragma once

#include <functional>
#include <memory>

#include <glm/glm.hpp>

#include "../Actors/Actor.h"
#include "../StdLib/String.h"
#include "../StdLib/DynamicArray.h"
#include "../Utilities/GameTimer.h"
#include "../ResourceCache/XmlLoader.h"

namespace BIEngine {

class IGamePhysics3D {
public:
   struct RaycastInfo {
      bool hasHit = false;
      glm::vec3 hitPosition;
      SharedPtr<Actor> hitActor = nullptr;
      glm::vec3 hitNormal{0.0f};
   };

   struct SweepContact {
      glm::vec3 position;
      glm::vec3 normal;
      glm::vec3 movingBoundsMin;
      ActorId hitActor;
   };
   // Returning true ends the move at this contact. Otherwise the sweep slides.
   using StopOnContact = std::function<bool(const SweepContact&)>;

   enum class BodyType {
      DYNAMIC,   // Учавствуют в полноценной физической симуляции
      KINEMATIC, // Могут двигаться благодаря прямым командам пользователя, но эффект от взаимодейтсвия будет односторонним - динамические объект будут реагировать на движение кинематических объектов, но не наоборот
      STATIC     // Вообще не учавствуют в физической симуляции (например, триггеры)
   };

   struct Shape {
      enum class Type { Box, Sphere, Capsule, TriangleMesh };
      Type type;
      glm::vec3 center{0.0f};
      glm::vec3 dimensions{0.0f};
      float radius = 0.0f;
      float height = 0.0f;
      DynamicArray<glm::vec3> vertices;
      DynamicArray<glm::ivec3> triangles;
   };

   struct ShapeCreationParams {
      BodyType bodyType;
      ActorId actorId;
      glm::vec3 pos;
      glm::vec3 eulerAngles;
      glm::vec3 angularFactor;
      String densityStr;
      String physicsMaterial;
      bool isTrigger;
   };

   virtual ~IGamePhysics3D() {};

   // Служебные функции
   virtual bool Initialize() = 0;
   virtual void SetGravity(const glm::vec3& gravity) = 0;
   virtual glm::vec3 GetGravity() const = 0;
   virtual void BeforeUpdate(const HashMap<ActorId, SharedPtr<Actor>>& pActorMap) = 0;
   virtual void OnUpdate(float dt) = 0;
   virtual void AfterUpdate(const HashMap<ActorId, SharedPtr<Actor>>& pActorMap) = 0;
   virtual void DrawRenderDiagnostics() = 0;

   // Инициализация физических объектов
   virtual void AddShapes(const DynamicArray<Shape>& shapes, const ShapeCreationParams& params) = 0;
   virtual void RemoveActor(ActorId id) = 0;

   // Взаимодейтсвие с физическим миром
   virtual void ApplyForce(const glm::vec3& forceVec, ActorId aid) = 0;
   virtual void ApplyTorque(const glm::vec3& torque, ActorId aid) = 0;
   virtual bool Translate(ActorId aid, const glm::vec3& displacement, const glm::vec3& angles,
                          const StopOnContact& stopOnContact = {}) = 0;

   virtual RaycastInfo Raycast(const glm::vec3& from, const glm::vec3& to,
                              ActorId ignoredActor = Actor::INVALID_ACTOR_ID) = 0;
   virtual RaycastInfo RaycastActor(ActorId actor, const glm::vec3& from, const glm::vec3& to) = 0;
   // Fraction of travel before a solid obstruction, or 1 for a clear sweep.
   virtual float SphereCastFraction(const glm::vec3& from, const glm::vec3& to, float radius, ActorId ignoredActor) = 0;

   // Явные способы задать актерам пространственные характеристики
   virtual void RotateY(ActorId actorId, float angleRadians) = 0;
   virtual float GetOrientationY(ActorId actorId) const = 0;
   virtual void StopActor(ActorId actorId) = 0;
   virtual glm::vec3 GetVelocity(ActorId actorId) const = 0;
   virtual void SetVelocity(ActorId actorId, const glm::vec3& vel) = 0;
   virtual glm::vec3 GetAngularVelocity(ActorId actorId) const = 0;
   virtual void SetAngularVelocity(ActorId actorId, const glm::vec3& vel) = 0;
   virtual void SetPosition(const ActorId id, const glm::vec3& position) = 0;
   virtual glm::vec3 GetPosition(const ActorId id) const = 0;
};

extern IGamePhysics3D* CreateGamePhysics3D();
extern IGamePhysics3D* CreateNullPhysics3D();

} // namespace BIEngine
