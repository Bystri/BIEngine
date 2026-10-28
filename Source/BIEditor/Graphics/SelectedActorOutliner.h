#pragma once

#include "../Widgets/ActorEditorWidget.h"
#include "../../BIEngine/StdLib/SharedPtr.h"
#include "../../BIEngine/Renderer/ShadersLoader.h"
#include "../../BIEngine/Graphics/GraphicsTechnique.h"
#include "../../BIEngine/Renderer/Mesh.h"
#include "../../BIEngine/Renderer/Framebuffer.h"

class SelectedActorOutliner : public BIEngine::IGraphicsTechnique {
public:
   SelectedActorOutliner(ActorEditorWidget* pActorEditorWidget)
      : m_pActorEditorWidget(pActorEditorWidget)
   {
   }

   bool Init() override;

   void OnRender(BIEngine::Scene* const pScene, BIEngine::RenderItemsStorage* const pStorage);

private:
   bool ResizeMask(int width, int height);
   void OutlineActor(BIEngine::ActorId actorId, const BIEngine::ColorRgba& outlineColor, BIEngine::Scene* const pScene, BIEngine::RenderItemsStorage* const pStorage);

   ActorEditorWidget* m_pActorEditorWidget;

   BIEngine::SharedPtr<BIEngine::ShaderProgram> m_pSolidColorSp;
   BIEngine::SharedPtr<BIEngine::ShaderProgram> m_pOutlineSp;
   BIEngine::SharedPtr<BIEngine::Mesh> m_pScreenMesh;
   BIEngine::SharedPtr<BIEngine::Framebuffer> m_pMaskFramebuffer;
   BIEngine::SharedPtr<BIEngine::Framebuffer> m_pMultisampleFramebuffer;
   BIEngine::SharedPtr<BIEngine::Texture2D> m_pMaskTexture;
   BIEngine::SharedPtr<BIEngine::Texture2DMultisample> m_pMultisampleTexture;
};
