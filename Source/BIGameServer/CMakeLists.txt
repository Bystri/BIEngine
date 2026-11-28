add_executable(BIGameServer
    BIGSEventListener.cpp
    BIGameServer.cpp
    BINetworkManagerServer.cpp
)

biengine_configure_target(BIGameServer)
target_link_libraries(BIGameServer PRIVATE BIEngine::BIGame)
