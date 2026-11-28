add_executable(BIGameClient
    AnimationControllerComponent.cpp
    BICameraManager.cpp
    BIGCEventListener.cpp
    BIGameClient.cpp
    BIInputActionController.cpp
    BINetworkManagerClient.cpp
)

biengine_configure_target(BIGameClient)
target_link_libraries(BIGameClient PRIVATE BIEngine::BIGame)
