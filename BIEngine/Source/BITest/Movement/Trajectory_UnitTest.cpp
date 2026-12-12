#include "gtest/gtest.h"

#include <cmath>
#include <cstring>
#include <limits>

#include "../../BIEngine/Movement/TrajectoryLoader.h"
#include "../../BIEngine/Movement/TrajectoryPlayer.h"
#include "../../BIEngine/Actors/ActorFactory.h"
#include "../../BIEngine/Actors/TransformComponent.h"
#include "../../BIEngine/Actors/TrajectoryMovementComponent.h"

namespace {
using namespace BIEngine;

constexpr float Tolerance = 0.0001f;
constexpr float QuarterTurn = 90.0f;

SharedPtr<Trajectory> MakeTrack(bool turn = false)
{
   DynamicArray<TrajectoryKey> keys = {
      {0.0, {}}, {1.0, {glm::vec3(2.0f, 0.0f, 0.0f),
         glm::angleAxis(glm::radians(turn ? QuarterTurn : 0.0f), glm::vec3(0.0f, 1.0f, 0.0f))}}};
   return Trajectory::Create(keys);
}

TEST(TrajectoryTest, SamplesAndClampsPositionAndRotation)
{
   auto track = MakeTrack(true);
   ASSERT_TRUE(track);
   EXPECT_DOUBLE_EQ(track->GetDuration(), 1.0);
   EXPECT_FLOAT_EQ(track->Sample(-1.0).position.x, 0.0f);
   EXPECT_FLOAT_EQ(track->Sample(2.0).position.x, 2.0f);
   const auto middle = track->Sample(0.5);
   EXPECT_FLOAT_EQ(middle.position.x, 1.0f);
   const auto forward = middle.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
   EXPECT_NEAR(forward.x, std::sqrt(0.5f), Tolerance);
   EXPECT_NEAR(forward.z, -std::sqrt(0.5f), Tolerance);
}

TEST(TrajectoryTest, AccumulatesTurningLoopsAndIsIndependentOfStepSize)
{
   auto track = MakeTrack(true);
   TrajectoryTransform whole;
   ASSERT_TRUE(track->GetDelta(0.0, 2.5, true, whole));
   TrajectoryTransform subdivided;
   constexpr uint32_t stepCount = 10;
   constexpr double step = 0.25;
   for (uint32_t index = 0; index < stepCount; ++index) {
      TrajectoryTransform delta;
      ASSERT_TRUE(track->GetDelta(index * step, (index + 1) * step, true, delta));
      subdivided.position += subdivided.rotation * delta.position;
      subdivided.rotation = glm::normalize(subdivided.rotation * delta.rotation);
   }
   EXPECT_NEAR(whole.position.x, 1.0f, Tolerance);
   EXPECT_NEAR(whole.position.z, -2.0f, Tolerance);
   EXPECT_NEAR(glm::length(whole.position - subdivided.position), 0.0f, Tolerance);
   EXPECT_NEAR(std::abs(glm::dot(whole.rotation, subdivided.rotation)), 1.0f, Tolerance);
   ASSERT_TRUE(track->GetDelta(0.75, 1.25, true, whole));
   EXPECT_NEAR(glm::length(whole.position), std::sqrt(0.5f), Tolerance);
}

TEST(TrajectoryTest, RejectsInvalidTracksAndTimeWithoutWritingOutput)
{
   DynamicArray<TrajectoryKey> keys;
   EXPECT_FALSE(Trajectory::Create(keys));
   keys = {{0.0, {}}, {0.0, {}}};
   EXPECT_FALSE(Trajectory::Create(keys));
   keys.Back().time = 1.0;
   keys.Front().time = 0.1;
   EXPECT_FALSE(Trajectory::Create(keys));
   keys.Front().time = 0.0;
   keys.Back().transform.rotation = glm::quat(0.0f, 0.0f, 0.0f, 0.0f);
   EXPECT_FALSE(Trajectory::Create(keys));
   TrajectoryTransform delta;
   delta.position.x = 7.0f;
   auto track = MakeTrack();
   EXPECT_FALSE(track->GetDelta(1.0, 0.0, true, delta));
   EXPECT_FALSE(track->GetDelta(0.0, std::numeric_limits<double>::infinity(), true, delta));
   EXPECT_FALSE(track->GetDelta(0.0, std::numeric_limits<double>::max(), true, delta));
   EXPECT_FLOAT_EQ(delta.position.x, 7.0f);
}

TEST(TrajectoryTest, UsesFirstKeyAsReferenceFrame)
{
   const auto rotation = glm::angleAxis(glm::radians(QuarterTurn), glm::vec3(0.0f, 1.0f, 0.0f));
   const DynamicArray<TrajectoryKey> keys = {
      {0.0, {glm::vec3(10.0f, 0.0f, 0.0f), rotation}},
      {1.0, {glm::vec3(10.0f, 0.0f, -2.0f), rotation}}};
   auto track = Trajectory::Create(keys);
   ASSERT_TRUE(track);
   TrajectoryTransform delta;
   ASSERT_TRUE(track->GetDelta(0.0, 1.0, false, delta));
   EXPECT_NEAR(delta.position.x, 2.0f, Tolerance);
   EXPECT_NEAR(delta.position.z, 0.0f, Tolerance);
   EXPECT_NEAR(delta.rotation.w, 1.0f, Tolerance);
}

TEST(TrajectoryPlayerTest, StopsAtEndAndRestoresReplayClock)
{
   TrajectoryPlayer player;
   player.SetTrajectory(MakeTrack());
   TrajectoryPlaybackState state;
   state.playing = true;
   state.rate = 2.0f;
   ASSERT_TRUE(player.SetState(state));
   TrajectoryTransform delta;
   ASSERT_TRUE(player.Advance(0.25f, delta));
   const auto snapshot = player.GetState();
   EXPECT_DOUBLE_EQ(snapshot.time, 0.5);
   EXPECT_FLOAT_EQ(delta.position.x, 1.0f);
   ASSERT_TRUE(player.Advance(2.0f, delta));
   EXPECT_FALSE(player.GetState().playing);
   EXPECT_DOUBLE_EQ(player.GetState().time, 1.0);
   EXPECT_FLOAT_EQ(delta.position.x, 1.0f);
   EXPECT_FALSE(player.Advance(1.0f, delta));
   ASSERT_TRUE(player.SetState(snapshot));
   ASSERT_TRUE(player.Advance(0.25f, delta));
   EXPECT_FLOAT_EQ(delta.position.x, 1.0f);
   state.rate = 0.0f;
   EXPECT_FALSE(player.SetState(state));
   EXPECT_DOUBLE_EQ(player.GetState().time, 1.0);
}

TEST(TrajectoryPlayerTest, LoopsPausesAndRejectsBadSteps)
{
   TrajectoryPlayer player;
   player.SetTrajectory(MakeTrack());
   TrajectoryPlaybackState state;
   state.playing = true;
   state.looped = true;
   ASSERT_TRUE(player.SetState(state));
   TrajectoryTransform delta;
   EXPECT_FALSE(player.Advance(-1.0f, delta));
   EXPECT_FALSE(player.Advance(std::numeric_limits<float>::quiet_NaN(), delta));
   ASSERT_TRUE(player.Advance(3.5f, delta));
   EXPECT_FLOAT_EQ(delta.position.x, 7.0f);
   EXPECT_TRUE(player.GetState().playing);
   state = player.GetState();
   state.playing = false;
   ASSERT_TRUE(player.SetState(state));
   EXPECT_FALSE(player.Advance(1.0f, delta));
   EXPECT_DOUBLE_EQ(player.GetState().time, 3.5);
}

TEST(TrajectoryLoaderTest, ReadsVersionedXmlAndRejectsMalformedKeys)
{
   ASSERT_TRUE(ResCache::Create(1, MakeShared<ResourceDirFile>("BIEngine/Source/BITest/Movement/Fixtures")));
   const auto parse = [](const char* xml) {
      auto handle = MakeShared<ResHandle>("inline.bitraj", nullptr, 0, ResCache::Get());
      TrajectoryResourceLoader loader;
      return loader.LoadResource(const_cast<char*>(xml), static_cast<uint32_t>(std::strlen(xml)), handle);
   };
   EXPECT_TRUE(parse("<Trajectory version='1'><Key time='0' x='0' y='0' z='0'/>"
                     "<Key time='1' x='2' y='0' z='0' qw='2' qx='0' qy='0' qz='0'/></Trajectory>"));
   EXPECT_FALSE(parse("<Trajectory version='2'/>"));
   EXPECT_FALSE(parse("<Trajectory version='1'><Key time='0' x='0' y='0'/></Trajectory>"));
   EXPECT_FALSE(parse("<Trajectory version='1'><Key time='0' x='0' y='0' z='0'/>"
                      "<Key time='1' x='2' y='0' z='0' qw='1'/></Trajectory>"));
   EXPECT_FALSE(parse("<Trajectory version='1'><Key time='0' x='0' y='0' z='0'/>"
                      "<Key time='0' x='2' y='0' z='0'/></Trajectory>"));
   EXPECT_FALSE(parse("<Trajectory version='1'>"));
   ResCache::Destroy();
}

class TrajectoryFactory : public ActorFactory {
public:
   using ActorFactory::CreateActorFromRootElement;
};

TEST(TrajectoryLoaderTest, LoadsResourceThroughCache)
{
   ASSERT_TRUE(ResCache::Create(1, MakeShared<ResourceDirFile>("BIEngine/Source/BITest/Movement/Fixtures")));
   ResCache::Get()->RegisterLoader(MakeShared<TrajectoryResourceLoader>());
   {
      auto handle = ResCache::Get()->GetHandle("straight.bitraj");
      EXPECT_TRUE(handle && DynamicPointerCast<Trajectory>(handle->GetExtra()));
   }
   ResCache::Destroy();
}

class TrajectoryComponentTest : public testing::Test {
protected:
   void SetUp() override
   {
      startHandler = EventManager::Get()->AddListener([this](IEventDataPtr event) {
         starts.PushBack(StaticPointerCast<EvtData_Trajectory_Started>(event));
      }, EvtData_Trajectory_Started::sk_EventType);
      endHandler = EventManager::Get()->AddListener([this](IEventDataPtr event) {
         ends.PushBack(StaticPointerCast<EvtData_Trajectory_Ended>(event));
      }, EvtData_Trajectory_Ended::sk_EventType);
      tinyxml2::XMLDocument document;
      ASSERT_EQ(document.Parse("<Actor name='TrajectoryTest'><Components><TransformComponent/>"
         "<TrajectoryMovementComponent/></Components></Actor>"), tinyxml2::XML_SUCCESS);
      TrajectoryFactory factory;
      actor = factory.CreateActorFromRootElement(document.RootElement());
      ASSERT_TRUE(actor);
      component = actor->GetComponent<TrajectoryMovementComponent>(TrajectoryMovementComponent::g_CompId).Lock();
      transform = actor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
      ASSERT_TRUE(component);
      ASSERT_TRUE(transform);
   }
   void TearDown() override
   {
      component->Deactivate();
      EventManager::Get()->TickUpdate();
      EventManager::Get()->RemoveListener(startHandler);
      EventManager::Get()->RemoveListener(endHandler);
   }
   SharedPtr<Actor> actor;
   SharedPtr<TrajectoryMovementComponent> component;
   SharedPtr<TransformComponent> transform;
   DynamicArray<SharedPtr<EvtData_Trajectory_Started>> starts;
   DynamicArray<SharedPtr<EvtData_Trajectory_Ended>> ends;
   EventManager::DelegateHandler startHandler = 0;
   EventManager::DelegateHandler endHandler = 0;
};

TEST_F(TrajectoryComponentTest, WaitsForPointerAndMovesProgrammaticTrajectory)
{
   component->OnFixedUpdate(0.5f);
   EXPECT_EQ(transform->GetPosition(), glm::vec3(0.0f));
   EXPECT_FALSE(component->GetTrajectory());
   EXPECT_FALSE(component->Resume());
   EXPECT_FALSE(component->Play(nullptr));
   EventManager::Get()->TickUpdate();
   EXPECT_TRUE(starts.Empty());
   EXPECT_TRUE(ends.Empty());

   auto track = MakeTrack();
   ASSERT_TRUE(component->Play(track));
   EventManager::Get()->TickUpdate();
   ASSERT_EQ(starts.Size(), 1);
   EXPECT_EQ(starts.Front()->GetActorId(), actor->GetId());
   EXPECT_EQ(starts.Front()->GetTrajectory().Get(), track.Get());
   component->OnFixedUpdate(0.5f);
   EXPECT_NEAR(transform->GetPosition().x, 1.0f, Tolerance);
   component->OnFixedUpdate(0.5f);
   EventManager::Get()->TickUpdate();
   ASSERT_EQ(ends.Size(), 1);
   EXPECT_EQ(ends.Front()->GetActorId(), actor->GetId());
   EXPECT_EQ(ends.Front()->GetTrajectory().Get(), track.Get());
   EXPECT_EQ(ends.Front()->GetReason(), TrajectoryEndReason::Completed);
   component->OnFixedUpdate(1.0f);
   component->Stop();
   EventManager::Get()->TickUpdate();
   EXPECT_EQ(ends.Size(), 1);
   tinyxml2::XMLDocument saved;
   auto xml = component->GenerateXml(&saved);
   EXPECT_EQ(xml->FirstAttribute(), nullptr);
}

TEST_F(TrajectoryComponentTest, MovesInActorFrameAndRestoresReplayClockSilently)
{
   transform->SetWorldTransformMatrix(glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 0.0f, 0.0f))
      * glm::mat4_cast(glm::angleAxis(glm::radians(QuarterTurn), glm::vec3(0.0f, 1.0f, 0.0f)))
      * glm::scale(glm::mat4(1.0f), glm::vec3(2.0f, 3.0f, 4.0f)));
   ASSERT_TRUE(component->Play(MakeTrack()));
   component->OnFixedUpdate(0.5f);
   EXPECT_NEAR(transform->GetPosition().x, 10.0f, Tolerance);
   EXPECT_NEAR(transform->GetPosition().z, -1.0f, Tolerance);
   EXPECT_NEAR(transform->GetSize().x, 2.0f, Tolerance);
   const auto state = component->GetPlaybackState();
   const auto world = transform->GetWorldTransformMatrix();
   component->OnFixedUpdate(0.25f);
   ASSERT_TRUE(component->SetPlaybackState(state));
   transform->SetWorldTransformMatrix(world);
   component->OnFixedUpdate(0.25f);
   EXPECT_NEAR(transform->GetPosition().z, -1.5f, Tolerance);
   EventManager::Get()->TickUpdate();
   EXPECT_EQ(starts.Size(), 1);
   EXPECT_TRUE(ends.Empty());
}

TEST_F(TrajectoryComponentTest, PauseResumeAndStopHaveOneLifecycle)
{
   auto track = MakeTrack();
   ASSERT_TRUE(component->Play(track, 2.0f, true));
   component->OnFixedUpdate(1.5f);
   EXPECT_NEAR(transform->GetPosition().x, 6.0f, Tolerance);
   component->Pause();
   component->OnFixedUpdate(1.0f);
   EXPECT_DOUBLE_EQ(component->GetPlaybackState().time, 3.0);
   ASSERT_TRUE(component->Resume());
   component->OnFixedUpdate(0.5f);
   EXPECT_NEAR(transform->GetPosition().x, 8.0f, Tolerance);
   EXPECT_FALSE(component->Play(nullptr));
   EXPECT_FALSE(component->Play(track, 0.0f));
   component->Stop();
   component->Stop();
   EventManager::Get()->TickUpdate();
   ASSERT_EQ(starts.Size(), 1);
   ASSERT_EQ(ends.Size(), 1);
   EXPECT_EQ(ends.Front()->GetReason(), TrajectoryEndReason::Stopped);
   EXPECT_FALSE(component->GetTrajectory());
}

TEST_F(TrajectoryComponentTest, ReplacementAndDeactivationEndPausedPlayback)
{
   auto first = MakeTrack();
   auto second = MakeTrack(true);
   ASSERT_TRUE(component->Play(first));
   component->Pause();
   ASSERT_TRUE(component->Play(second));
   component->Deactivate();
   component->Deactivate();
   EventManager::Get()->TickUpdate();
   ASSERT_EQ(starts.Size(), 2);
   ASSERT_EQ(ends.Size(), 2);
   EXPECT_EQ(ends[0]->GetTrajectory().Get(), first.Get());
   EXPECT_EQ(ends[0]->GetReason(), TrajectoryEndReason::Replaced);
   EXPECT_EQ(ends[1]->GetTrajectory().Get(), second.Get());
   EXPECT_EQ(ends[1]->GetReason(), TrajectoryEndReason::Stopped);
}

TEST_F(TrajectoryComponentTest, RegularPlaybackApiAlwaysEmitsLifecycleEvents)
{
   constexpr float Rate = 1.0f;
   constexpr bool Looped = false;
   ASSERT_TRUE(component->Play(MakeTrack(), Rate, Looped));
   component->OnFixedUpdate(0.5f);
   const auto state = component->GetPlaybackState();
   ASSERT_TRUE(component->Play(MakeTrack(true), Rate, Looped));
   ASSERT_TRUE(component->SetPlaybackState(state));
   EXPECT_DOUBLE_EQ(component->GetPlaybackState().time, state.time);
   component->OnFixedUpdate(0.5f);
   ASSERT_TRUE(component->Play(MakeTrack(), Rate, Looped));
   component->Stop();
   EventManager::Get()->TickUpdate();
   ASSERT_EQ(starts.Size(), 3);
   ASSERT_EQ(ends.Size(), 3);
   EXPECT_EQ(ends[0]->GetReason(), TrajectoryEndReason::Replaced);
   EXPECT_EQ(ends[1]->GetReason(), TrajectoryEndReason::Completed);
   EXPECT_EQ(ends[2]->GetReason(), TrajectoryEndReason::Stopped);
   EXPECT_FALSE(component->GetTrajectory());
}

} // namespace

