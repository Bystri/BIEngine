#include "gtest/gtest.h"

#include "../../BIEngine/Actors/ActorFactory.h"
#include "../../BIEngine/Graphics/AnimationSampler.h"

namespace {
using namespace BIEngine;

constexpr float DurationTicks = 4.0f;
constexpr int32_t TicksPerSecond = 2;

SharedPtr<Animation> MakeClip(bool looped)
{
   DynamicArray<BoneAnimChannel::KeyPosition> positions = {
      {glm::vec3(0.0f), 0.0f}, {glm::vec3(2.0f), 2.0f}, {glm::vec3(4.0f), DurationTicks}};
   DynamicArray<BoneAnimChannel::KeyRotation> rotations = {{glm::quat(1, 0, 0, 0), 0.0f}};
   DynamicArray<BoneAnimChannel::KeyScale> scales = {{glm::vec3(1.0f), 0.0f}};
   DynamicArray<BoneAnimChannel> channels;
   channels.EmplaceBack("Joint", positions, rotations, scales);
   return MakeShared<Animation>(DurationTicks, TicksPerSecond, channels, looped);
}

class TestActorFactory : public ActorFactory {
public:
   using ActorFactory::CreateActorFromRootElement;
};

class AnimationSamplerTest : public testing::Test {
protected:
   void SetUp() override
   {
      tinyxml2::XMLDocument doc;
      ASSERT_EQ(doc.Parse("<Actor name='Root'><Children><Actor name='Joint'/></Children></Actor>"), tinyxml2::XML_SUCCESS);
      TestActorFactory factory;
      actor = factory.CreateActorFromRootElement(doc.RootElement());
      ASSERT_TRUE(actor);
   }

   void ExpectJoint(float position)
   {
      const auto* joint = pose.GetBoneTranfromInfo("Joint");
      ASSERT_NE(joint, nullptr);
      EXPECT_FLOAT_EQ(joint->GetPos().x, position);
      EXPECT_FLOAT_EQ(joint->GetOrientation().w, 1.0f);
      EXPECT_FLOAT_EQ(joint->GetScale().x, 1.0f);
   }

   SharedPtr<Actor> actor;
   AnimationPose pose;
};

TEST_F(AnimationSamplerTest, ScrubsClosedIntervalIndependentlyOfPlayback)
{
   auto clip = MakeClip(true);
   AnimationSampler sampler(clip);
   sampler.CalculatePoseForActor(actor.Get(), pose, 1.0f);
   ExpectJoint(2.0f);
   sampler.SamplePoseAtTime(actor.Get(), pose, clip->GetDurationSeconds());
   ExpectJoint(4.0f);
   sampler.SamplePoseAtTime(actor.Get(), pose, 1.5f);
   ExpectJoint(3.0f);
   sampler.SamplePoseAtTime(actor.Get(), pose, -1.0f);
   ExpectJoint(0.0f);
   sampler.SamplePoseAtTime(actor.Get(), pose, 3.0f);
   ExpectJoint(4.0f);
   sampler.CalculatePoseForActor(actor.Get(), pose, 0.0f);
   ExpectJoint(2.0f);
   sampler.CalculatePoseForActor(actor.Get(), pose, 5.0f);
   ExpectJoint(0.0f);
}

TEST_F(AnimationSamplerTest, HoldsFinalPoseAndClearsUnmatchedChannels)
{
   AnimationSampler sampler(MakeClip(false));
   sampler.CalculatePoseForActor(actor.Get(), pose, 5.0f);
   ExpectJoint(4.0f);
   sampler.SamplePoseAtTime(nullptr, pose, 0.0f);
   EXPECT_EQ(pose.GetBoneTranfromInfo("Joint"), nullptr);
}
} // namespace
