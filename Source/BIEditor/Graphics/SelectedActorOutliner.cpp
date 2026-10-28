#include "SelectedActorOutliner.h"

#include "../../BIEngine/Renderer/MeshGeometryGenerator.h"

bool SelectedActorOutliner::Init()
{
   const BIEngine::String solidColorPath = "effects/solidColor.bisp";
   auto solidColorSp = BIEngine::StaticPointerCast<BIEngine::ShaderProgramData>(BIEngine::ResCache::Get()->GetHandle(solidColorPath)->GetExtra());
   m_pSolidColorSp = solidColorSp->GetShaderProgram();

   const BIEngine::String outlinePath = "effects/selectionOutline.bisp";
   auto outlineSp = BIEngine::StaticPointerCast<BIEngine::ShaderProgramData>(BIEngine::ResCache::Get()->GetHandle(outlinePath)->GetExtra());
   m_pOutlineSp = outlineSp->GetShaderProgram();
   m_pScreenMesh = BIEngine::MakeShared<BIEngine::Mesh>(BIEngine::MeshGeometryGenerator::CreateGrid(2.0f, 2.0f, 2, 2));
   return true;
}

bool SelectedActorOutliner::ResizeMask(int width, int height)
{
   if (m_pMaskTexture && m_pMaskTexture->GetWidth() == width && m_pMaskTexture->GetHeight() == height) {
      return true;
   }

   BIEngine::Texture2D::CreationParams params;
   params.WrapS = BIEngine::Texture2D::TextureWrap::CLAMP_TO_EDGE;
   params.WrapT = BIEngine::Texture2D::TextureWrap::CLAMP_TO_EDGE;
   m_pMaskTexture = BIEngine::Texture2D::Create(width, height, BIEngine::Texture::SizedFormat::R_16_F, BIEngine::Texture::Format::RED, nullptr, params);
   m_pMultisampleTexture = BIEngine::Texture2DMultisample::Create(width, height, BIEngine::Texture::SizedFormat::R_16_F, 4);
   m_pMaskFramebuffer = BIEngine::MakeShared<BIEngine::Framebuffer>();
   m_pMultisampleFramebuffer = BIEngine::MakeShared<BIEngine::Framebuffer>();
   FramebufferAttach(m_pMaskFramebuffer, BIEngine::FramebufferAttachementType::COLOR, m_pMaskTexture);
   FramebufferAttach(m_pMultisampleFramebuffer, BIEngine::FramebufferAttachementType::COLOR, m_pMultisampleTexture);

   if (!m_pMaskFramebuffer->Check() || !m_pMultisampleFramebuffer->Check()) {
      m_pMaskTexture = nullptr;
      return false;
   }
   return true;
}

void SelectedActorOutliner::OutlineActor(BIEngine::ActorId actorId, const BIEngine::ColorRgba& outlineColor, BIEngine::Scene* const pScene, BIEngine::RenderItemsStorage* const pStorage)
{
    if (actorId == BIEngine::Actor::INVALID_ACTOR_ID)
    {
        return;
    }

    const auto& opaqueItems = pStorage->GetOpaqueRenderItems();
    bool hasSelectedItems = false;
    for (const auto& ritem : opaqueItems) {
        if (ritem.actorId == actorId) {
            hasSelectedItems = true;
            break;
        }
    }

    if (!hasSelectedItems) {
        return;
    }

    auto pRenderer = pScene->GetRenderer();
    auto pRenderTarget = pRenderer->m_pRenderTarget;


    pRenderer->SetRenderTarget(m_pMultisampleFramebuffer);
    pRenderer->Clear(BIEngine::RenderDevice::ClearFlag::COLOR, BIEngine::ColorRgba(0.0f, 0.0f, 0.0f, 0.0f));

    // Accumulate every mesh before extracting the object's outer silhouette.
    for (const auto& ritem : opaqueItems) {
        if (ritem.actorId != actorId) {
            continue;
        }
        BIEngine::RenderCommand maskCommand(ritem.VAO, ritem.IndicesSize, m_pSolidColorSp);
        maskCommand.Transform = ritem.ModelTransform;
        maskCommand.RenderState.DepthTest = false;
        maskCommand.RenderState.DepthWrite = false;
        maskCommand.RenderState.StencilAction = BIEngine::RenderDevice::Func::ALWAYS;
        maskCommand.RenderState.StencilFuncRefValue = 0;
        maskCommand.RenderState.StencilFuncMask = 0xFF;
        maskCommand.GetShaderProgramState().SetColorRgba("color", BIEngine::ColorRgba(1.0f, 1.0f, 1.0f, 1.0f));
        pRenderer->DrawRenderCommand(maskCommand);
    }

    // Resolve MSAA coverage so fractional pixel widths have smooth edges.
    Blit(m_pMultisampleFramebuffer, m_pMaskFramebuffer, BIEngine::g_pApp->m_options.screenWidth, BIEngine::g_pApp->m_options.screenHeight);
    pRenderer->SetRenderTarget(pRenderTarget);

    BIEngine::RenderCommand outlineCommand(m_pScreenMesh->GetVao(), m_pScreenMesh->GetIndices().Size(), m_pOutlineSp);
    outlineCommand.RenderState.Cull = false;
    outlineCommand.RenderState.DepthTest = false;
    outlineCommand.RenderState.DepthWrite = false;
    outlineCommand.RenderState.StencilAction = BIEngine::RenderDevice::Func::ALWAYS;
    outlineCommand.RenderState.StencilFuncRefValue = 0;
    outlineCommand.RenderState.StencilFuncMask = 0xFF;
    outlineCommand.RenderState.Blend = true;
    outlineCommand.RenderState.BlendSrc = BIEngine::RenderDevice::BlendFunc::ONE;
    outlineCommand.RenderState.BlendDst = BIEngine::RenderDevice::BlendFunc::ONE_MINUS_SRC_ALPHA;
    auto& shaderState = outlineCommand.GetShaderProgramState();
    shaderState.AddTexture(0, m_pMaskTexture);
    shaderState.SetInteger("selectionMask", 0);
    shaderState.SetFloat("outlineWidthPx", 2.5f);
    shaderState.SetColorRgba("outlineColor", outlineColor);
    pRenderer->DrawRenderCommand(outlineCommand);
}

void SelectedActorOutliner::OnRender(BIEngine::Scene* const pScene, BIEngine::RenderItemsStorage* const pStorage)
{
   const bool maskReady = ResizeMask(BIEngine::g_pApp->m_options.screenWidth, BIEngine::g_pApp->m_options.screenHeight);
   if (!maskReady) {
      return;
   }

   OutlineActor(m_pActorEditorWidget->GetCurrentSelectedActorId(), BIEngine::COLOR_RED, pScene, pStorage);
   OutlineActor(m_pActorEditorWidget->GetHoveredActorId(), BIEngine::COLOR_YELLOW, pScene, pStorage);
}
