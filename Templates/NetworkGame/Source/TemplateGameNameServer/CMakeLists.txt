add_executable(TemplateGameNameServer
    BIGSEventListener.cpp
    TemplateGameNameServer.cpp
    BINetworkManagerServer.cpp
)

biengine_configure_target(TemplateGameNameServer)
target_link_libraries(TemplateGameNameServer PRIVATE BIEngine::TemplateGameName)
