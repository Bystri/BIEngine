add_executable(TemplateGameNameClient
    AnimationControllerComponent.cpp
    BICameraManager.cpp
    BIGCEventListener.cpp
    TemplateGameNameClient.cpp
    BIInputActionController.cpp
    BINetworkManagerClient.cpp
)

biengine_configure_target(TemplateGameNameClient)
target_link_libraries(TemplateGameNameClient PRIVATE BIEngine::TemplateGameName)
