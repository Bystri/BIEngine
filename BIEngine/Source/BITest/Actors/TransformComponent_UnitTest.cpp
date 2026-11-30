#include "gtest/gtest.h"

#include "../../BIEngine/Actors/ActorFactory.h"
#include "../../BIEngine/Actors/TransformComponent.h"
#include <glm/gtx/euler_angles.hpp>

namespace {

using namespace BIEngine;
constexpr float TransformEpsilon = 0.001f;

// Build real actors without starting GameApp or activating unrelated systems.
class TransformActorFactory : public ActorFactory {
public:
   using ActorFactory::CreateActorFromRootElement;
};

glm::mat4 MakeTransform(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& size)
{
   const glm::vec3 radians = glm::radians(rotation);
   return glm::translate(glm::mat4(1.0f), position) *
          glm::eulerAngleZYX(radians.z, radians.y, radians.x) *
          glm::scale(glm::mat4(1.0f), size);
}

void ExpectMatrix(const glm::mat4& actual, const glm::mat4& expected)
{
   for (int column = 0; column < 4; ++column) {
      for (int row = 0; row < 4; ++row) {
         EXPECT_NEAR(actual[column][row], expected[column][row], TransformEpsilon)
            << "column " << column << ", row " << row;
      }
   }
}

void ExpectVector(const glm::vec3& actual, const glm::vec3& expected)
{
   for (int i = 0; i < 3; ++i) {
      EXPECT_NEAR(actual[i], expected[i], TransformEpsilon);
   }
}

class TransformComponentTest : public testing::Test {
protected:
   void SetUp() override
   {
      tinyxml2::XMLDocument document;
      ASSERT_EQ(document.Parse(
         "<Actor name='parent'><Components><TransformComponent/>"
         "</Components><Children><Actor name='child'><Components>"
         "<TransformComponent/></Components></Actor></Children></Actor>"), tinyxml2::XML_SUCCESS);
      parent = factory.CreateActorFromRootElement(document.RootElement());
      ASSERT_TRUE(parent != nullptr);
      child = parent->GetChildren()[0];
      parentTransform = parent->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
      transform = child->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   }

   void ExpectConsistentMatrices()
   {
      const glm::mat4 expected = parentTransform->GetWorldTransformMatrix() * transform->GetLocalTransformMatrix();
      ExpectMatrix(transform->GetWorldTransformMatrix(), expected);
      ExpectMatrix(transform->GetWorldToLocalTransformMatrix() * expected, glm::mat4(1.0f));
   }

   TransformActorFactory factory;
   SharedPtr<Actor> parent;
   SharedPtr<Actor> child;
   SharedPtr<TransformComponent> parentTransform;
   SharedPtr<TransformComponent> transform;
};

TEST_F(TransformComponentTest, LocalSettersImmediatelyComposeWithParent)
{
   parentTransform->SetLocalTransformMatrix(MakeTransform({10, -5, 7}, {25, -40, 65}, {2, 3, 4}));
   transform->SetLocalPosition({1, 2, -3});
   ExpectConsistentMatrices();
   transform->SetLocalRotation({-15, 30, 55});
   ExpectConsistentMatrices();
   transform->SetLocalSize({0.5f, 2, 3});
   ExpectConsistentMatrices();
   ExpectVector(transform->GetLocalPosition(), {1, 2, -3});
   ExpectVector(transform->GetLocalRotation(), {-15, 30, 55});
   ExpectVector(transform->GetLocalSize(), {0.5f, 2, 3});
   ExpectMatrix(transform->GetLocalTransformMatrix(), MakeTransform({1, 2, -3}, {-15, 30, 55}, {0.5f, 2, 3}));
}

TEST_F(TransformComponentTest, LocalMatrixSetterUpdatesWorldAndInverseImmediately)
{
   parentTransform->SetLocalTransformMatrix(MakeTransform({3, 4, 5}, {10, 20, 30}, {2, 3, 4}));
   const glm::mat4 local = MakeTransform({7, -2, 1}, {20, 35, -15}, {1, 2, 3});
   transform->SetLocalTransformMatrix(local);
   ExpectMatrix(transform->GetLocalTransformMatrix(), local);
   ExpectConsistentMatrices();
}

TEST_F(TransformComponentTest, WorldMatrixUsesInverseParentAndPreservesShear)
{
   parentTransform->SetLocalTransformMatrix(MakeTransform({10, -5, 7}, {25, -40, 65}, {2, 3, 4}));
   const glm::mat4 world = MakeTransform({-3, 8, 2}, {-20, 35, 15}, {0.5f, 2, 3});
   transform->SetWorldTransformMatrix(world);
   ExpectMatrix(transform->GetWorldTransformMatrix(), world);
   ExpectMatrix(transform->GetLocalTransformMatrix(), glm::inverse(parentTransform->GetWorldTransformMatrix()) * world);
   ExpectConsistentMatrices();
   GameTimer timer;
   transform->OnUpdate(timer);
   ExpectMatrix(transform->GetWorldTransformMatrix(), world);
   // Moving a sheared transform must preserve its linear part.
   transform->SetPosition({6, 7, 8});
   glm::mat4 moved = world;
   moved[3] = glm::vec4(6, 7, 8, 1);
   ExpectMatrix(transform->GetWorldTransformMatrix(), moved);
   ExpectConsistentMatrices();
}

TEST_F(TransformComponentTest, WorldTrsSettersDoNotTreatAnglesOrScaleAsPoints)
{
   parentTransform->SetLocalTransformMatrix(MakeTransform({10, -5, 7}, {25, -40, 65}, {2, 3, 4}));
   transform->SetWorldTransformMatrix(MakeTransform({1, 2, 3}, {10, 20, 30}, {2, 3, 4}));
   transform->SetRotation({-20, 15, 60});
   ExpectMatrix(transform->GetWorldTransformMatrix(), MakeTransform({1, 2, 3}, {-20, 15, 60}, {2, 3, 4}));
   ExpectConsistentMatrices();
   transform->SetSize({0.5f, 1.5f, 2.5f});
   ExpectMatrix(transform->GetWorldTransformMatrix(), MakeTransform({1, 2, 3}, {-20, 15, 60}, {0.5f, 1.5f, 2.5f}));
   ExpectConsistentMatrices();
}

TEST_F(TransformComponentTest, RootWorldSettersUpdateLocalMatrixAndCaches)
{
   const glm::mat4 world = MakeTransform({1, 2, 3}, {20, 35, 50}, {2, 3, 4});
   parentTransform->SetWorldTransformMatrix(world);
   ExpectMatrix(parentTransform->GetLocalTransformMatrix(), world);
   parentTransform->SetPosition({7, 8, 9});
   const glm::mat4 moved = MakeTransform({7, 8, 9}, {20, 35, 50}, {2, 3, 4});
   ExpectMatrix(parentTransform->GetWorldTransformMatrix(), moved);
   ExpectMatrix(parentTransform->GetLocalTransformMatrix(), moved);
   ExpectMatrix(parentTransform->GetWorldToLocalTransformMatrix() * moved, glm::mat4(1.0f));
}

TEST_F(TransformComponentTest, WorldMatrixSurvivesXmlRoundTripWhenLocalTransformIsTrs)
{
   const glm::mat4 parentMatrix = MakeTransform({10, -5, 7}, {25, -40, 65}, {2, 3, 4});
   parentTransform->SetLocalTransformMatrix(parentMatrix);
   const glm::mat4 world = parentMatrix * MakeTransform({1, 2, 3}, {20, 35, 50}, {0.5f, 2, 3});
   transform->SetWorldTransformMatrix(world);
   tinyxml2::XMLDocument document;
   auto copy = factory.CreateActorFromRootElement(parent->ToXML(&document));
   auto copiedTransform = copy->GetChildren()[0]->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   ExpectMatrix(copiedTransform->GetWorldTransformMatrix(), world);
}

TEST_F(TransformComponentTest, ParentWithoutTransformUsesIdentity)
{
   tinyxml2::XMLDocument document;
   ASSERT_EQ(document.Parse(
      "<Actor name='parent'><Children><Actor name='child'>"
      "<Components><TransformComponent/></Components></Actor></Children></Actor>"), tinyxml2::XML_SUCCESS);
   auto root = factory.CreateActorFromRootElement(document.RootElement());
   auto component = root->GetChildren()[0]->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   const glm::mat4 world = MakeTransform({1, 2, 3}, {20, 35, 50}, {2, 3, 4});
   component->SetWorldTransformMatrix(world);
   ExpectMatrix(component->GetWorldTransformMatrix(), world);
   ExpectMatrix(component->GetLocalTransformMatrix(), world);
}

TEST_F(TransformComponentTest, NestedHierarchyUsesFullParentWorldMatrix)
{
   tinyxml2::XMLDocument document;
   ASSERT_EQ(document.Parse("<Actor name='grandchild'><Components><TransformComponent/></Components></Actor>"), tinyxml2::XML_SUCCESS);
   auto grandchild = factory.CreateActorFromRootElement(document.RootElement(), child.Get());
   child->AddChild(grandchild);
   auto grandchildTransform = grandchild->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   parentTransform->SetLocalTransformMatrix(MakeTransform({10, -5, 7}, {25, -40, 65}, {2, 3, 4}));
   transform->SetLocalTransformMatrix(MakeTransform({1, 2, 3}, {10, 20, 30}, {0.5f, 2, 3}));
   const glm::mat4 world = MakeTransform({-3, 4, 5}, {35, 15, -20}, {1, 2, 3});
   grandchildTransform->SetWorldTransformMatrix(world);
   ExpectMatrix(grandchildTransform->GetWorldTransformMatrix(), world);
   const glm::mat4 local = grandchildTransform->GetLocalTransformMatrix();
   parentTransform->SetLocalPosition({30, 20, 10});
   GameTimer timer;
   transform->OnUpdate(timer);
   grandchildTransform->OnUpdate(timer);
   ExpectMatrix(grandchildTransform->GetWorldTransformMatrix(), transform->GetWorldTransformMatrix() * local);
   ExpectMatrix(grandchildTransform->GetWorldToLocalTransformMatrix() * grandchildTransform->GetWorldTransformMatrix(), glm::mat4(1.0f));
}

} // namespace
