#include "WorldRenderPass.h"

#include "../Renderer/Renderbuffer.h"
#include "../Renderer/ShadersLoader.h"
#include "../Utilities/DebugDraw.h"

namespace BIEngine {

bool WorldRenderPass::InitInternal()
{
   GraphicsRenderPass::InitInternal();

   if (!Resize(m_screenWidth, m_screenHeight)) {
      return false;
   }

   const String commonPostProcessingShaderProgramPath = "effects/commonPostProcessing.bisp";
   auto shaderPgrogramData = StaticPointerCast<ShaderProgramData>(ResCache::Get()->GetHandle(commonPostProcessingShaderProgramPath)->GetExtra());
   m_pDefaultPostProcessor = MakeShared<PostProcessor>(shaderPgrogramData->GetShaderProgram());

   DebugDraw::Init();

   return true;
}

bool WorldRenderPass::Resize(int width, int height)
{
   if (width <= 0 || height <= 0) {
      return false;
   }
   auto intermediate = MakeShared<Framebuffer>();
   auto color = Texture2D::Create(width, height, Texture::SizedFormat::RGB_16_F, Texture::Format::RGB, nullptr);
   auto depth = Renderbuffer::Create(width, height, Renderbuffer::Format::DEPTH24_STENCIL8);
   FramebufferAttach(intermediate, FramebufferAttachementType::COLOR, color);
   FramebufferAttach(intermediate, FramebufferAttachementType::DEPTH_STENCIL, depth);
   if (!intermediate->Check()) {
      return false;
   }
   auto multisample = MakeShared<Framebuffer>();
   auto msColor = Texture2DMultisample::Create(width, height, Texture::SizedFormat::RGB_16_F, m_msaaSamples);
   auto msDepth = Renderbuffer::Create(width, height, Renderbuffer::Format::DEPTH24_STENCIL8, m_msaaSamples);
   FramebufferAttach(multisample, FramebufferAttachementType::COLOR, msColor);
   FramebufferAttach(multisample, FramebufferAttachementType::DEPTH_STENCIL, msDepth);
   if (!multisample->Check()) {
      return false;
   }
   m_intermediateFramebuffer = intermediate;
   m_colorIntermediateBuffer = color;
   m_depthStencilIntermediateRenderuffer = depth;
   m_multisamplingFramebuffer = multisample;
   m_colorMultisampleBuffer = msColor;
   m_depthStencilMultisampleRenderuffer = msDepth;
   m_screenWidth = width;
   m_screenHeight = height;
   return true;
}

void WorldRenderPass::PreRender(Scene* const pScene, const GameTimer& gt)
{
   GraphicsRenderPass::PreRender(pScene, gt);

   pScene->GetRenderer()->SetRenderTarget(m_multisamplingFramebuffer);

   glViewport(0, 0, pScene->GetRenderer()->GetScreenWidth(), pScene->GetRenderer()->GetScreenHeight());
   static const ColorRgba CLEAR_COLOR = ColorRgba(0.0f, 0.5f, 0.5f, 1.0f);
   pScene->GetRenderer()->Clear(RenderDevice::ClearFlag::COLOR | RenderDevice::ClearFlag::DEPTH | RenderDevice::ClearFlag::STENCIL, CLEAR_COLOR);
}

void WorldRenderPass::PostRender(Scene* const pScene, const GameTimer& gt)
{
#ifndef _RETAIL
   DebugDraw::Draw(gt);
#endif

   Blit(m_multisamplingFramebuffer, m_intermediateFramebuffer, pScene->GetRenderer()->GetScreenWidth(), pScene->GetRenderer()->GetScreenHeight());

   pScene->GetRenderer()->SetRenderTarget(m_pRenderTarget);
   m_pDefaultPostProcessor->Use(pScene->GetRenderer().Get(), m_colorIntermediateBuffer);

   GraphicsRenderPass::PostRender(pScene, gt);
}

} // namespace BIEngine
