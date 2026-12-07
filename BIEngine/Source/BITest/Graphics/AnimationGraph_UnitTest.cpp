#include "gtest/gtest.h"

#include "../../BIEngine/Actors/ActorFactory.h"
#include "../../BIEngine/Actors/TransformComponent.h"
#include "../../BIEngine/Graphics/AnimationGraph.h"

namespace {
using namespace BIEngine;

constexpr char GraphXml[] = R"(<AnimationGraph initial="10">
   <Float name="Speed"/>
   <State id="10" clip="idle"/><State id="20" clip="start"/><State id="30" clip="walk"/>
   <Transition id="1" from="10" to="20" blendSeconds="0.5"><Condition parameter="Speed" op="gt" value="0"/></Transition>
   <Transition id="2" from="20" to="10" blendSeconds="0.25"><Condition parameter="Speed" op="le" value="0"/></Transition>
   <Transition id="3" from="20" to="30" blendSeconds="0" atEnd="true"><Condition parameter="Speed" op="gt" value="0"/></Transition>
   <Transition id="4" from="30" to="10" blendSeconds="0"><Condition parameter="Speed" op="le" value="0"/></Transition>
</AnimationGraph>)";

class TestFactory : public ActorFactory {
public:
   using ActorFactory::CreateActorFromRootElement;
};

SharedPtr<Animation> MakeClip(float begin, float end, bool looped)
{
   DynamicArray<BoneAnimChannel::KeyPosition> positions = {{glm::vec3(begin), 0.0f}, {glm::vec3(end), 1.0f}};
   DynamicArray<BoneAnimChannel::KeyRotation> rotations = {{glm::quat(1, 0, 0, 0), 0.0f}};
   DynamicArray<BoneAnimChannel::KeyScale> scales = {{glm::vec3(1), 0.0f}};
   DynamicArray<BoneAnimChannel> channels;
   channels.EmplaceBack("Joint", positions, rotations, scales);
   return MakeShared<Animation>(1.0f, 1, channels, looped);
}

TEST(AnimationGraphTest, InterruptsFromVisiblePoseAndCarriesTimeAcrossClipEnd)
{
   tinyxml2::XMLDocument doc;
   ASSERT_EQ(doc.Parse(GraphXml), tinyxml2::XML_SUCCESS);
   auto graph = AnimationGraph::Parse(doc.RootElement());
   ASSERT_TRUE(graph);
   HashMap<String, SharedPtr<Animation>> clips;
   clips["idle"] = MakeClip(0, 0, true);
   clips["start"] = MakeClip(8, 8, false);
   clips["walk"] = MakeClip(16, 20, true);
   auto instance = AnimationGraphInstance::Bind(graph, clips);
   auto other = AnimationGraphInstance::Bind(graph, clips);
   ASSERT_TRUE(instance && other);
   ASSERT_EQ(doc.Parse("<Actor name='Joint'><Components><TransformComponent/></Components></Actor>"), tinyxml2::XML_SUCCESS);
   TestFactory factory;
   auto actor = factory.CreateActorFromRootElement(doc.RootElement());
   auto transform = actor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   Animator animator(actor.Get());
   instance->Reset(animator);
   ASSERT_TRUE(instance->SetFloat("Speed", 1.0f));
   instance->Update(0.25f, animator);
   EXPECT_EQ(instance->GetStateId(), 20);
   EXPECT_FLOAT_EQ(transform->GetLocalPosition().x, 4.0f);
   ASSERT_TRUE(instance->SetFloat("Speed", 0.0f));
   instance->Update(0.125f, animator);
   EXPECT_EQ(instance->GetStateId(), 10);
   EXPECT_FLOAT_EQ(transform->GetLocalPosition().x, 2.0f);
   instance->Reset(animator);
   ASSERT_TRUE(instance->SetFloat("Speed", 1.0f));
   instance->Update(1.5f, animator);
   EXPECT_EQ(instance->GetStateId(), 30);
   EXPECT_GT(transform->GetLocalPosition().x, 16.0f);
   EXPECT_EQ(other->GetStateId(), 10);
   Animator otherAnimator(actor.Get());
   other->Reset(otherAnimator);
   other->Update(0.1f, otherAnimator);
   EXPECT_EQ(other->GetStateId(), 10);
   ASSERT_TRUE(instance->SetFloat("Speed", 0.0f));
   instance->Update(0.1f, animator);
   EXPECT_EQ(instance->GetStateId(), 10);
   EXPECT_FLOAT_EQ(transform->GetLocalPosition().x, 0.0f);
}

TEST(AnimationGraphTest, RejectsInvalidEdgesAndMissingClipBindings)
{
   tinyxml2::XMLDocument doc;
   ASSERT_EQ(doc.Parse(GraphXml), tinyxml2::XML_SUCCESS);
   auto* root = doc.RootElement();
   auto graph = AnimationGraph::Parse(root);
   ASSERT_TRUE(graph);
   EXPECT_FALSE(AnimationGraphInstance::Bind(graph, {}));
   auto* edge = root->FirstChildElement("Transition");
   edge->SetAttribute("to", 999);
   EXPECT_FALSE(AnimationGraph::Parse(root));
   edge->SetAttribute("to", 20);
   edge->FirstChildElement()->SetAttribute("parameter", "Unknown");
   EXPECT_FALSE(AnimationGraph::Parse(root));
}

TEST(AnimationGraphTest, AnyStateDoesNotRestartTheActiveClip)
{
   tinyxml2::XMLDocument doc;
   ASSERT_EQ(doc.Parse(GraphXml), tinyxml2::XML_SUCCESS);
   doc.RootElement()->FirstChildElement("Transition")->SetAttribute("from", "*");
   auto graph = AnimationGraph::Parse(doc.RootElement());
   ASSERT_TRUE(graph);
   HashMap<String, SharedPtr<Animation>> clips;
   clips["idle"] = MakeClip(0, 0, true);
   clips["start"] = MakeClip(2, 8, false);
   clips["walk"] = MakeClip(8, 8, true);
   auto instance = AnimationGraphInstance::Bind(graph, clips);
   ASSERT_TRUE(instance);
   ASSERT_EQ(doc.Parse("<Actor name='Joint'><Components><TransformComponent/></Components></Actor>"), tinyxml2::XML_SUCCESS);
   TestFactory factory;
   auto actor = factory.CreateActorFromRootElement(doc.RootElement());
   Animator animator(actor.Get());
   instance->Reset(animator);
   ASSERT_TRUE(instance->SetFloat("Speed", 1.0f));
   instance->Update(0.5f, animator);
   EXPECT_EQ(instance->GetStateId(), 20);
   instance->Update(0.5f, animator);
   EXPECT_EQ(instance->GetStateId(), 30);
   instance->Update(0.25f, animator);
   EXPECT_EQ(instance->GetStateId(), 20);
}
}
