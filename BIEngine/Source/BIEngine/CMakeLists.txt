# Bundled libraries and platform code currently require Windows/MSVC x64.
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "BIEngine currently requires Windows, MSVC and x64 dependencies.")
endif()

set(BIENGINE_THIRD_PARTY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdParty"
    CACHE PATH "Directory containing BIEngine's bundled dependencies")

set(LUAU_BUILD_CLI OFF CACHE BOOL "Build Luau CLI")
set(LUAU_BUILD_TESTS OFF CACHE BOOL "Build Luau tests")
add_subdirectory("${BIENGINE_THIRD_PARTY_DIR}/luau" luau EXCLUDE_FROM_ALL)

add_library(BIEngine)
target_link_libraries(BIEngine PUBLIC Luau.VM PRIVATE Luau.Compiler)
add_library(BIEngine::BIEngine ALIAS BIEngine)
target_compile_features(BIEngine PUBLIC cxx_std_17)
set_target_properties(BIEngine PROPERTIES
    CXX_EXTENSIONS OFF
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)

target_compile_options(BIEngine PRIVATE /W3 /sdl)
target_compile_definitions(BIEngine PRIVATE
    _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS _CRT_SECURE_NO_WARNINGS _MBCS
    "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:_RELEASE>"
    "$<$<CONFIG:Retail>:_RETAIL>"
)
target_include_directories(BIEngine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

foreach(include_dir IN ITEMS
    FMOD-2.03/core/inc bullet3/src
    glm tinyxml2 zlib glfw/include glad/include Chipmunk-7.0.3/include
    libogg-1.3.0/include libvorbis-1.3.2/include freetype-2.10.0/include
    assimp-5.3.1/include imgui
    recastnavigation-1.6.0/Recast/Include
    recastnavigation-1.6.0/Detour/Include
    recastnavigation-1.6.0/DetourTileCache/Include
    recastnavigation-1.6.0/DetourCrowd/Include
)
    target_include_directories(BIEngine SYSTEM PUBLIC
        "${BIENGINE_THIRD_PARTY_DIR}/${include_dir}")
endforeach()

# Use absolute imported library paths instead of global link directories.
# Non-Debug configurations use the prebuilt Release dependencies.
function(biengine_import_library name debug_path release_path)
    foreach(relative_path IN ITEMS "${debug_path}" "${release_path}")
        if(NOT EXISTS "${BIENGINE_THIRD_PARTY_DIR}/${relative_path}")
            message(FATAL_ERROR "Missing BIEngine dependency: ${BIENGINE_THIRD_PARTY_DIR}/${relative_path}")
        endif()
    endforeach()
    add_library(BIEngine::${name} UNKNOWN IMPORTED)
    set_target_properties(BIEngine::${name} PROPERTIES
        IMPORTED_CONFIGURATIONS "DEBUG;RELEASE"
        IMPORTED_LOCATION "${BIENGINE_THIRD_PARTY_DIR}/${release_path}"
        IMPORTED_LOCATION_DEBUG "${BIENGINE_THIRD_PARTY_DIR}/${debug_path}"
        IMPORTED_LOCATION_RELEASE "${BIENGINE_THIRD_PARTY_DIR}/${release_path}"
        MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release
        MAP_IMPORTED_CONFIG_MINSIZEREL Release
        MAP_IMPORTED_CONFIG_RETAIL Release
    )
    target_link_libraries(BIEngine PUBLIC BIEngine::${name})
endfunction()

biengine_import_library(FMOD FMOD-2.03/core/lib/x64/fmod_vc.lib FMOD-2.03/core/lib/x64/fmod_vc.lib)
biengine_import_library(GLFW glfw/x64/Debug/glfw3.lib glfw/x64/Release/glfw3.lib)
biengine_import_library(Zlib
    zlib/contrib/vstudio/vc14/x64/ZlibStatDebug/zlibstat.lib
    zlib/contrib/vstudio/vc14/x64/ZlibStatRelease/zlibstat.lib)
biengine_import_library(Chipmunk Chipmunk-7.0.3/src/Debug/chipmunk.lib Chipmunk-7.0.3/src/Release/chipmunk.lib)
biengine_import_library(FreeType freetype-2.10.0/objs/x64/Debug/freetype.lib freetype-2.10.0/objs/x64/Release/freetype.lib)
biengine_import_library(Assimp assimp-5.3.1/build/lib/Debug/assimp-vc143-mtd.lib assimp-5.3.1/build/lib/Release/assimp-vc143-mt.lib)
biengine_import_library(Ogg libogg-1.3.0/win32/VS2017/x64/Debug/libogg_static.lib libogg-1.3.0/win32/VS2017/x64/Release/libogg_static.lib)
foreach(name IN ITEMS vorbis vorbisfile)
    biengine_import_library(${name}
        libvorbis-1.3.2/win32/VS2017/x64/Debug/lib${name}_static.lib
        libvorbis-1.3.2/win32/VS2017/x64/Release/lib${name}_static.lib)
endforeach()
foreach(name IN ITEMS LinearMath BulletDynamics BulletCollision)
    biengine_import_library(${name}
        bullet3/build3/vs2010/x64/Debug/${name}.lib
        bullet3/build3/vs2010/x64/Release/${name}.lib)
endforeach()
foreach(name IN ITEMS Recast Detour DetourCrowd DetourTileCache)
    biengine_import_library(${name}
        recastnavigation-1.6.0/build/${name}/Debug/${name}-d.lib
        recastnavigation-1.6.0/build/${name}/Release/${name}.lib)
endforeach()
target_link_libraries(BIEngine PUBLIC opengl32 ws2_32)

function(biengine_copy_runtime target)
    set(runtime_files
        "${BIENGINE_THIRD_PARTY_DIR}/FMOD-2.03/core/lib/x64/fmod.dll"
        "${BIENGINE_THIRD_PARTY_DIR}/Chipmunk-7.0.3/src/$<IF:$<CONFIG:Debug>,Debug,Release>/chipmunk.dll"
        "${BIENGINE_THIRD_PARTY_DIR}/freetype-2.10.0/objs/x64/$<IF:$<CONFIG:Debug>,Debug,Release>/freetype.dll"
        "${BIENGINE_THIRD_PARTY_DIR}/assimp-5.3.1/build/bin/$<IF:$<CONFIG:Debug>,Debug,Release>/assimp-vc143-mt$<$<CONFIG:Debug>:d>.dll"
    )
    if(BUILD_SHARED_LIBS AND NOT target STREQUAL "BIEngine")
        list(APPEND runtime_files "$<TARGET_FILE:BIEngine>")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${runtime_files} "$<TARGET_FILE_DIR:${target}>"
        VERBATIM)
endfunction()

if(BUILD_SHARED_LIBS)
    biengine_copy_runtime(BIEngine)
endif()

# Small dependencies compiled directly into the engine, as in the MSVC project.
target_sources(BIEngine PRIVATE
    "${BIENGINE_THIRD_PARTY_DIR}/glad/src/glad.c"
    "${BIENGINE_THIRD_PARTY_DIR}/tinyxml2/tinyxml2.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/imgui.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/imgui_demo.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/imgui_draw.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/imgui_tables.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/imgui_widgets.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/backends/imgui_impl_glfw.cpp"
    "${BIENGINE_THIRD_PARTY_DIR}/imgui/backends/imgui_impl_opengl3.cpp"
)

target_sources(BIEngine PRIVATE
    Debug/AnimationGraphCanvas.cpp
    Debug/AnimationGraphDebug.cpp
    Actors/Actor.cpp
    Actors/ActorFactory.cpp
    Actors/TagManager.cpp
    Actors/TagComponent.cpp
    Actors/AnimationComponent.cpp
    Actors/BoneComponent.cpp
    Actors/LightComponent.cpp
    Actors/MeshComponent.cpp
    Actors/NavAgentComponent.cpp
    Actors/NetworkReplicatedComponent.cpp
    Actors/Physics2DComponent.cpp
    Actors/Physics3DComponent.cpp
    Actors/Physics2DTriggerComponent.cpp
    Actors/PlayerComponent.cpp
    Actors/RenderComponent.cpp
    Actors/ScriptComponent.cpp
    Actors/SkeletonComponent.cpp
    Actors/SkinnedMeshComponent.cpp
    Actors/TransformComponent.cpp
    Actors/TrajectoryMovementComponent.cpp
    Movement/Trajectory.cpp
    Movement/TrajectoryLoader.cpp
    Movement/TrajectoryPlayer.cpp
    Audio/Audio.cpp
    Audio/AudioBuffer.cpp
    Audio/AudioGroupManager.cpp
    Audio/AudioManager.cpp
    Audio/fmod/fmodAudioBuffer.cpp
    Audio/fmod/fmodAudioGroup.cpp
    Audio/fmod/fmodAudioGroupManager.cpp
    Audio/fmod/fmodAudioManager.cpp
    Audio/fmod/fmodAudioSound.cpp
    Audio/SoundLoader.cpp
    Audio/SoundProcess.cpp
    EngineCore/GameApp.cpp
    EngineCore/GameLogic.cpp
    EventManager/EventManager.cpp
    EventManager/Events.cpp
    Graphics/Animation.cpp
    Graphics/AnimationBlender.cpp
    Graphics/AnimationLoader.cpp
    Graphics/AnimationGraph.cpp
    Graphics/AnimationPose.cpp
    Graphics/AnimationSampler.cpp
    Graphics/Animator.cpp
    Graphics/BoneAnimChannel.cpp
    Graphics/Camera.cpp
    Graphics/GraphicsRenderPass.cpp
    Graphics/LightGraphicsTechnique.cpp
    Graphics/Material.cpp
    Graphics/MaterialLoader.cpp
    Graphics/Model.cpp
    Graphics/ModelLoader.cpp
    Graphics/OpaqueGraphicsTechnique.cpp
    Graphics/PointLightShadowGraphicsTechnique.cpp
    Graphics/RenderItemsStorage.cpp
    Graphics/Scene.cpp
    Graphics/DirLightShadowGraphicsTechnique.cpp
    Graphics/Skybox.cpp
    Graphics/SkyboxGraphicsTechnique.cpp
    Graphics/Sprite.cpp
    Graphics/WorldRenderPass.cpp
    Math/Math.cpp
    Math/Rect.cpp
    Math/Transform.cpp
    Math/Trigonometry.cpp
    Navigation/AiCrowdTargeter.cpp
    Navigation/AiCrowdTargeterRecast.cpp
    Navigation/NavChunkyTriMesh.cpp
    Navigation/NavCrowd.cpp
    Navigation/NavInputMeshesManager.cpp
    Navigation/NavMeshGenerator.cpp
    Navigation/NavMeshInputGeom.cpp
    Navigation/NavMeshManager.cpp
    Navigation/NavSoloMeshGenerator.cpp
    Navigation/NavWorld.cpp
    Network/DeliveryNotificationManager.cpp
    Network/NetworkClient.cpp
    Network/NetworkManager.cpp
    Network/NetworkMessagesManager.cpp
    Network/NetworkProtocol.cpp
    Network/NetworkProtocolsManager.cpp
    Network/NetworkServer.cpp
    Network/Replication/NetworkReferenceResolver.cpp
    Network/Replication/ObjectReplicationProtocol.cpp
    Network/Replication/ReplicationActionWriter.cpp
    Network/Replication/ReplicationHeader.cpp
    Network/Replication/ReplicationObjectActor/ReplicationObjectActor.cpp
    Network/Replication/ReplicationObjectActor/TransformReplicationUnit.cpp
    Network/RpcProtocol.cpp
    Network/Serialization.cpp
    Network/Socket.cpp
    Physics/Physics2D.cpp
    Physics/Physics3D.cpp
    Physics/Physics2DEventListener.cpp
    Physics/Physics3DEventListener.cpp
    Physics/PhysicsDebugDrawer.cpp
    ProcessManager/DelayProcess.cpp
    ProcessManager/Process.cpp
    ProcessManager/ProcessManager.cpp
    Renderer/Color.cpp
    Renderer/ConstantsBuffer.cpp
    Renderer/Framebuffer.cpp
    Renderer/Mesh.cpp
    Renderer/MeshGeometryGenerator.cpp
    Renderer/MeshLoader.cpp
    Renderer/PostProcessor.cpp
    Renderer/Renderbuffer.cpp
    Renderer/RenderDevice.cpp
    Renderer/Renderer.cpp
    Renderer/RenderState.cpp
    Renderer/ShaderProgram.cpp
    Renderer/ShaderProgramState.cpp
    Renderer/ShadersLoader.cpp
    Renderer/Skeleton.cpp
    Renderer/SkinnedMesh.cpp
    Renderer/SkinnedMeshLoader.cpp
    Renderer/Texture.cpp
    Renderer/ImageLoader.cpp
    Renderer/TextureLoader.cpp
    Renderer/Vertex.cpp
    ResourceCache/ResourceFileSystem.cpp
    ResourceCache/DirFile.cpp
    ResourceCache/ResCache.cpp
    ResourceCache/XmlLoader.cpp
    ResourceCache/ZipFile.cpp
    Scripting/ScriptRuntime.cpp
    Scripting/ScriptExports/ScriptExportsActors.cpp
    Scripting/ScriptExports/ScriptExportsNetwork.cpp
    StdLib/Assert.cpp
    UserInterface/HumanView.cpp
    UserInterface/UserInterface.cpp
    Utilities/DebugDraw.cpp
    Utilities/GameTimer.cpp
    Utilities/Logger.cpp
    Utilities/String.cpp
    Utilities/TimeWeightedAverage.cpp
)
