#include "gtest/gtest.h"

#include "../../BIEngine/EngineCore/GameLogic.h"

namespace {
using namespace BIEngine;

class TagTestFactory : public ActorFactory {
public:
   TagTestFactory() { g_pGameLogic = &m_logic; }
   ~TagTestFactory() { g_pGameLogic = m_previous; }

   using ActorFactory::CreateActorFromRootElement;

private:
   GameLogic* m_previous = g_pGameLogic;
   GameLogic m_logic;
};

TEST(TagComponentTest, TracksActiveActorsAndRoundTripsTags)
{
   TagTestFactory factory;
   auto& tags = g_pGameLogic->GetTagManager();
   tinyxml2::XMLDocument doc;
   doc.Parse("<Actor name='Car'><Components><TagComponent>"
             "<Tag name='Vehicle'/><Tag name='Traffic'/></TagComponent></Components></Actor>");
   auto first = factory.CreateActorFromRootElement(doc.RootElement());
   ASSERT_TRUE(first);
   EXPECT_TRUE(tags.GetTagged("Vehicle").Empty());
   first->OnLevelLoaded();
   first->SetActivate(true);
   tinyxml2::XMLDocument copy;
   auto second = factory.CreateActorFromRootElement(first->ToXML(&copy));
   ASSERT_TRUE(second);
   second->Activate();
   tags.AddTag(second, "Vehicle");
   EXPECT_EQ(tags.GetTagged("Vehicle").Size(), 2);
   EXPECT_EQ(tags.GetTagged("Traffic").Size(), 2);
   first->SetActivate(false);
   const auto& vehicles = tags.GetTagged("Vehicle");
   ASSERT_EQ(vehicles.Size(), 1);
   EXPECT_EQ(vehicles.CBegin()->second.Lock().Get(), second.Get());
   first->SetActivate(true);
   second->Destroy();
   EXPECT_EQ(tags.GetTagged("Traffic").Size(), 1);
   first->Destroy();
   EXPECT_TRUE(tags.GetTagged("Vehicle").Empty());
   EXPECT_TRUE(tags.GetTagged("Traffic").Empty());
}

TEST(TagComponentTest, ModifiesTagsWithoutActivatingInactiveActors)
{
   TagTestFactory factory;
   auto& tags = g_pGameLogic->GetTagManager();
   tinyxml2::XMLDocument doc;
   doc.Parse("<Actor name='Car'><Components/></Actor>");
   auto actor = factory.CreateActorFromRootElement(doc.RootElement());
   ASSERT_TRUE(actor);
   doc.Parse("<Actor><Components><TagComponent><Tag name='Vehicle'/></TagComponent></Components></Actor>");
   factory.ModifyActor(actor, doc.RootElement());
   EXPECT_TRUE(tags.GetTagged("Vehicle").Empty());
   actor->Activate();
   EXPECT_EQ(tags.GetTagged("Vehicle").Size(), 1);
   doc.Parse("<Actor><Components><TagComponent><Tag name='Parked'/></TagComponent></Components></Actor>");
   factory.ModifyActor(actor, doc.RootElement());
   EXPECT_TRUE(tags.GetTagged("Vehicle").Empty());
   EXPECT_EQ(tags.GetTagged("Parked").Size(), 1);
   actor.Reset();
   EXPECT_TRUE(tags.GetTagged("Parked").Empty());
}
} // namespace
