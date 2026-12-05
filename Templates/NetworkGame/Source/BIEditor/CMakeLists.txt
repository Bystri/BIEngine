add_executable(BIEditor
    BIEditor.cpp
    Widgets/TransformManipulator.cpp
    3rdParty/ImGuizmo/ImGuizmo.cpp
    Graphics/ActorPickingTechnique.cpp
    Graphics/SelectedActorOutliner.cpp
    Widgets/ActorEditorWidget.cpp
    Widgets/NumEditWidget.cpp
)

biengine_configure_target(BIEditor)
target_link_libraries(BIEditor PRIVATE BIEngine::TemplateGameName)
