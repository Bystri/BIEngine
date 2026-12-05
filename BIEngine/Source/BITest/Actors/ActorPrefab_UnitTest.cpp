#include "gtest/gtest.h"

#include "../../BIEngine/Actors/ActorFactory.h"
#include "../../BIEngine/Actors/TransformComponent.h"
#include "../../BIEngine/ResourceCache/XmlLoader.h"

namespace {
using namespace BIEngine;

class PrefabFactory : public ActorFactory {
public:
   using ActorFactory::CreateActorFromRootElement;
};

class ActorPrefabTest : public testing::Test {
protected:
   void SetUp() override
   {
      ASSERT_TRUE(ResCache::Create(1, MakeShared<ResourceDirFile>("BIEngine/Source/BITest/Actors/Prefabs")));
      ResCache::Get()->RegisterLoader(MakeShared<XmlResourceLoader>());
   }

   void TearDown() override { ResCache::Destroy(); }

   SharedPtr<Actor> Create(const char* xml)
   {
      tinyxml2::XMLDocument doc;
      if (doc.Parse(xml) != tinyxml2::XML_SUCCESS) {
         return nullptr;
      }
      return factory.CreateActorFromRootElement(doc.RootElement());
   }
   PrefabFactory factory;
};

TEST_F(ActorPrefabTest, RuntimeInstancesInheritIndependentlyAndSerializeExpanded)
{
   auto group = Create("<Actor name='Group'><Children>"
                       "<Actor prefab='base.xml' name='Placed'><Components><TransformComponent>"
                       "<Position x='7' y='8' z='9'/></TransformComponent></Components></Actor>"
                       "<Actor prefab='base.xml'/></Children></Actor>");
   ASSERT_TRUE(group);
   ASSERT_EQ(group->GetChildren().Size(), 2);
   auto placed = group->GetChildren()[0];
   auto base = group->GetChildren()[1];
   ASSERT_EQ(placed->GetChildren().Size(), 1);
   ASSERT_EQ(base->GetChildren().Size(), 1);
   EXPECT_NE(placed->GetId(), base->GetId());
   EXPECT_NE(placed->GetChildren()[0]->GetId(), base->GetChildren()[0]->GetId());
   EXPECT_STREQ(placed->GetName().CStr(), "Placed");
   EXPECT_STREQ(base->GetName().CStr(), "Base");

   auto transform = placed->GetComponent<TransformComponent>("TransformComponent").Lock();
   ASSERT_TRUE(transform);
   EXPECT_EQ(transform->GetLocalPosition(), glm::vec3(7, 8, 9));
   EXPECT_EQ(transform->GetLocalSize(), glm::vec3(2, 3, 4));
   EXPECT_EQ(base->GetComponent<TransformComponent>("TransformComponent").Lock()->GetLocalPosition(), glm::vec3(1, 2, 3));
   transform->SetLocalPosition({10, 11, 12});

   tinyxml2::XMLDocument doc;
   auto saved = group->ToXML(&doc);
   auto first = saved->FirstChildElement("Children")->FirstChildElement("Actor");
   EXPECT_EQ(first->Attribute("prefab"), nullptr);
   EXPECT_NE(first->FirstChildElement("Children")->FirstChildElement("Actor"), nullptr);

   auto restored = factory.CreateActorFromRootElement(saved);
   ASSERT_TRUE(restored);
   auto restoredTransform = restored->GetChildren()[0]->GetComponent<TransformComponent>("TransformComponent").Lock();
   EXPECT_EQ(restoredTransform->GetLocalPosition(), glm::vec3(10, 11, 12));
   EXPECT_EQ(restoredTransform->GetLocalSize(), glm::vec3(2, 3, 4));
}

TEST_F(ActorPrefabTest, RejectsMissingAndCyclicReferences)
{
   EXPECT_FALSE(Create("<Actor prefab='missing.xml'/>"));
   EXPECT_FALSE(Create("<Actor prefab='cycle.xml'/>"));
   EXPECT_TRUE(Create("<Actor prefab='base.xml'/>"));
}
} // namespace