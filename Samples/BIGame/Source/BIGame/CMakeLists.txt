add_library(BIGame STATIC
    BICameraManager.cpp
    BIEventListener.cpp
    BIFlyCameraSystem.cpp
    BIGame.cpp
    BIGameController.cpp
    CharacterMovementComponent.cpp
    Combat/CombatControllerComponent.cpp
    Combat/CombatStateComponent.cpp
    Combat/DamagableComponent.cpp
    Combat/HealthStateComponent.cpp
    Locomotion/LocomotionInfoComponent.cpp
    Movement/CharacterInputHistory.cpp
    Movement/CharacterMovementReconciler.cpp
    Movement/CharacterMovementSimulator.cpp
    Movement/RemoteCharacterDeadReckoning.cpp
    Movement/ServerCharacterInputProcessor.cpp
    Movement/ServerCharacterInputQueue.cpp
    Network/AttachedActorReplicationUnit.cpp
    Network/BINetworkRPCs.cpp
    Network/CombatReplicationUnit.cpp
    Network/EventNetworkProtocol.cpp
    Network/HealthStateReplicationUnit.cpp
    Network/LocomotionInfoReplicationUnit.cpp
    Network/OutgoingEventHistory.cpp
    PlayerComponent.cpp
    PlayerCommandBinderComponent.cpp
    PlayerManager/PlayerManager.cpp
)

biengine_configure_target(BIGame)
add_library(BIEngine::BIGame ALIAS BIGame)
target_link_libraries(BIGame PUBLIC BIEngine::BIEngine)
target_include_directories(BIGame PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
