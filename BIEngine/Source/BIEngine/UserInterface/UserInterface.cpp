#include "UserInterface.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "../StdLib/SharedPtr.h"
#include "../Renderer/ShaderProgram.h"
#include "../Renderer/ShadersLoader.h"
#include "../Utilities/Logger.h"

namespace BIEngine {
namespace {
constexpr uint32_t FontPixelHeight = 24;
constexpr uint32_t AsciiGlyphCount = 128;
constexpr int32_t QuadVertexCount = 6;
constexpr int32_t VertexComponentCount = 4;
constexpr int32_t FreeTypeFractionalBits = 6;

// Keep UI rendering independent of the last world material and of later passes.
class UiRenderState {
public:
   UiRenderState()
   {
      glGetIntegerv(GL_CURRENT_PROGRAM, &program);
      glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
      glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
      glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
      glActiveTexture(GL_TEXTURE0);
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
      glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
      glBindSampler(0, 0);
      glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
      glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
      glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
      glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
      glGetIntegerv(GL_BLEND_EQUATION_RGB, &equationRgb);
      glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equationAlpha);
      blend = glIsEnabled(GL_BLEND);
      depth = glIsEnabled(GL_DEPTH_TEST);
      cull = glIsEnabled(GL_CULL_FACE);
      stencil = glIsEnabled(GL_STENCIL_TEST);
      scissor = glIsEnabled(GL_SCISSOR_TEST);
      glEnable(GL_BLEND);
      glBlendEquation(GL_FUNC_ADD);
      glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      glDisable(GL_DEPTH_TEST);
      glDisable(GL_CULL_FACE);
      glDisable(GL_STENCIL_TEST);
      glDisable(GL_SCISSOR_TEST);
   }

   ~UiRenderState()
   {
      Restore(GL_BLEND, blend);
      Restore(GL_DEPTH_TEST, depth);
      Restore(GL_CULL_FACE, cull);
      Restore(GL_STENCIL_TEST, stencil);
      Restore(GL_SCISSOR_TEST, scissor);
      glBlendEquationSeparate(equationRgb, equationAlpha);
      glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
      glUseProgram(program);
      glBindVertexArray(vao);
      glBindBuffer(GL_ARRAY_BUFFER, buffer);
      glBindTexture(GL_TEXTURE_2D, texture);
      glBindSampler(0, sampler);
      glActiveTexture(activeTexture);
   }

private:
   static void Restore(uint32_t capability, GLboolean enabled)
   {
      if (enabled) {
         glEnable(capability);
      } else {
         glDisable(capability);
      }
   }
   int32_t program, vao, buffer, activeTexture, texture, sampler;
   int32_t srcRgb, dstRgb, srcAlpha, dstAlpha, equationRgb, equationAlpha;
   GLboolean blend, depth, cull, stencil, scissor;
};

struct Character {
   uint32_t texture = 0;
   glm::ivec2 size{0};
   glm::ivec2 bearing{0};
   uint32_t advance = 0;
};
} // namespace

class TextRenderer {
public:
   ~TextRenderer()
   {
      for (const auto& entry : m_characters) {
         glDeleteTextures(1, &entry.second.texture);
      }
      glDeleteBuffers(1, &m_vbo);
      glDeleteVertexArrays(1, &m_vao);
   }

   bool Init()
   {
      auto vertex = ResCache::Get()->GetHandle("Effects/text_2d.vs");
      auto fragment = ResCache::Get()->GetHandle("Effects/text_2d.frag");
      auto font = ResCache::Get()->GetHandle("Fonts/arial.ttf");
      if (!vertex || !fragment || !font) {
         Logger::WriteErrorLog("UI: missing text shader or font");
         return false;
      }
      UiRenderState state;
      m_shader.Compile(StaticPointerCast<ShaderData>(vertex->GetExtra())->GetShaderIndex(),
         StaticPointerCast<ShaderData>(fragment->GetExtra())->GetShaderIndex());
      int32_t linked = GL_FALSE;
      glGetProgramiv(m_shader.GetId(), GL_LINK_STATUS, &linked);
      if (linked != GL_TRUE) {
         return false;
      }
      m_shader.SetInteger("text", 0, true);

      FT_Library library = nullptr;
      if (FT_Init_FreeType(&library)) {
         Logger::WriteErrorLog("UI: cannot initialize FreeType");
         return false;
      }
      FT_Face face = nullptr;
      if (FT_New_Memory_Face(library, reinterpret_cast<const FT_Byte*>(font->Buffer()), font->Size(), 0, &face)) {
         FT_Done_FreeType(library);
         Logger::WriteErrorLog("UI: cannot load font");
         return false;
      }
      if (FT_Set_Pixel_Sizes(face, 0, FontPixelHeight)) {
         FT_Done_Face(face);
         FT_Done_FreeType(library);
         return false;
      }
      int32_t unpackAlignment = 0;
      glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpackAlignment);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      for (uint32_t c = 0; c < AsciiGlyphCount; ++c) {
         if (FT_Load_Char(face, c, FT_LOAD_RENDER)) {
            continue;
         }
         Character glyph;
         glyph.size = glm::ivec2(face->glyph->bitmap.width, face->glyph->bitmap.rows);
         glyph.bearing = glm::ivec2(face->glyph->bitmap_left, face->glyph->bitmap_top);
         glyph.advance = static_cast<uint32_t>(face->glyph->advance.x);
         if (glyph.size.x > 0 && glyph.size.y > 0) {
            glGenTextures(1, &glyph.texture);
            glBindTexture(GL_TEXTURE_2D, glyph.texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, glyph.size.x, glyph.size.y, 0, GL_RED, GL_UNSIGNED_BYTE, face->glyph->bitmap.buffer);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
         }
         m_characters.Insert(static_cast<char>(c), glyph);
      }
      glPixelStorei(GL_UNPACK_ALIGNMENT, unpackAlignment);
      FT_Done_Face(face);
      FT_Done_FreeType(library);

      glGenVertexArrays(1, &m_vao);
      glGenBuffers(1, &m_vbo);
      glBindVertexArray(m_vao);
      glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
      glBufferData(GL_ARRAY_BUFFER, sizeof(float) * QuadVertexCount * VertexComponentCount, nullptr, GL_DYNAMIC_DRAW);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(0, VertexComponentCount, GL_FLOAT, GL_FALSE, VertexComponentCount * sizeof(float), nullptr);
      return true;
   }

   void Resize(int32_t width, int32_t height) { m_viewport = glm::vec2(width, height); }
   void SetReferenceResolution(float width, float height) { m_reference = glm::vec2(width, height); }
   float GetCanvasScale() const
   {
      if (m_reference.x <= 0.0f || m_reference.y <= 0.0f) {
         return 1.0f;
      }
      return glm::min(m_viewport.x / m_reference.x, m_viewport.y / m_reference.y);
   }
   glm::vec2 GetViewport() const { return m_viewport; }
   glm::vec2 Measure(const String& text, float scale) const
   {
      float width = 0.0f;
      for (const char c : text) {
         const auto glyph = m_characters.Find(c);
         if (glyph != m_characters.End()) {
            width += static_cast<float>(glyph->second.advance >> FreeTypeFractionalBits) * scale;
         }
      }
      return glm::vec2(width, FontPixelHeight * scale);
   }
   void RenderText(const String& text, float x, float y, float scale, const glm::vec3& color)
   {
      m_shader.SetVector3f("textColor", color, true);
      m_shader.SetMatrix4("uiProjection", glm::ortho(0.0f, m_viewport.x, m_viewport.y, 0.0f));
      glActiveTexture(GL_TEXTURE0);
      glBindVertexArray(m_vao);
      glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
      auto capitalH = m_characters.Find('H');
      const float baseline = capitalH != m_characters.End() ? static_cast<float>(capitalH->second.bearing.y) : FontPixelHeight;
      for (const char c : text) {
         auto entry = m_characters.Find(c);
         if (entry == m_characters.End()) {
            continue;
         }
         const Character& glyph = entry->second;
         const float left = x + glyph.bearing.x * scale;
         const float top = y + (baseline - glyph.bearing.y) * scale;
         const float right = left + glyph.size.x * scale;
         const float bottom = top + glyph.size.y * scale;
         const float vertices[QuadVertexCount][VertexComponentCount] = {
            {left, bottom, 0.0f, 1.0f}, {right, top, 1.0f, 0.0f}, {left, top, 0.0f, 0.0f},
            {left, bottom, 0.0f, 1.0f}, {right, bottom, 1.0f, 1.0f}, {right, top, 1.0f, 0.0f}};
         if (glyph.texture != 0) {
            glBindTexture(GL_TEXTURE_2D, glyph.texture);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
            glDrawArrays(GL_TRIANGLES, 0, QuadVertexCount);
         }
         x += static_cast<float>(glyph.advance >> FreeTypeFractionalBits) * scale;
      }
   }

private:
   uint32_t m_vao = 0;
   uint32_t m_vbo = 0;
   ShaderProgram m_shader;
   HashMap<char, Character> m_characters;
   glm::vec2 m_viewport{1.0f};
   glm::vec2 m_reference{0.0f};
};

Text::Text(int id, TextRenderer& renderer)
   : IElementUI(id), m_renderer(renderer)
{
}

void Text::OnRender(const GameTimer& gt)
{
   if (!m_visible) {
      return;
   }
   const float canvasScale = m_renderer.GetCanvasScale();
   const float scale = m_scale * canvasScale;
   const glm::vec2 position = m_anchor * m_renderer.GetViewport() + glm::vec2(m_x, m_y) * canvasScale
      - m_pivot * m_renderer.Measure(m_text, scale);
   if (m_shadowOffset != glm::vec2(0.0f)) {
      const glm::vec2 shadow = position + m_shadowOffset * canvasScale;
      m_renderer.RenderText(m_text, shadow.x, shadow.y, scale, m_shadowColor);
   }
   m_renderer.RenderText(m_text, position.x, position.y, scale, m_color);
}

UserInterface::UserInterface()
   : m_nextId(0)
{
}

UserInterface::~UserInterface()
{
   Shutdown();
}

bool UserInterface::Init(uint32_t width, uint32_t height)
{
   Shutdown();
   if (width == 0 || height == 0) {
      return false;
   }
   m_textRenderer = new TextRenderer();
   if (!m_textRenderer->Init()) {
      Shutdown();
      return false;
   }
   Resize(width, height);
   return true;
}

void UserInterface::Resize(int width, int height)
{
   if (m_textRenderer && width > 0 && height > 0) {
      m_textRenderer->Resize(width, height);
   }
}

void UserInterface::SetReferenceResolution(float width, float height)
{
   if (m_textRenderer) {
      m_textRenderer->SetReferenceResolution(width, height);
   }
}

void UserInterface::Shutdown()
{
   for (const auto& element : m_elements) {
      delete element.second;
   }
   m_elements.Clear();
   delete m_textRenderer;
   m_textRenderer = nullptr;
   m_nextId = 0;
}

int UserInterface::CreateStatic(float x, float y, float scale, const String& text)
{
   if (!m_textRenderer) {
      return -1;
   }
   Text* element = new Text(m_nextId, *m_textRenderer);
   element->SetCoord(x, y, scale);
   element->SetText(text);
   m_elements.Insert(m_nextId, element);
   return m_nextId++;
}

Text* UserInterface::GetStatic(int id)
{
   auto entry = m_elements.Find(id);
   return entry != m_elements.End() ? dynamic_cast<Text*>(entry->second) : nullptr;
}

void UserInterface::OnRender(const GameTimer& gt)
{
   if (!m_textRenderer || m_elements.Empty()) {
      return;
   }
   constexpr int32_t ViewportComponentCount = 4;
   int32_t viewport[ViewportComponentCount];
   glGetIntegerv(GL_VIEWPORT, viewport);
   if (viewport[2] <= 0 || viewport[3] <= 0) {
      return;
   }
   Resize(viewport[2], viewport[3]);
   UiRenderState state;
   // IDs are creation order, which also defines the painter's order.
   for (int32_t id = 0; id < m_nextId; ++id) {
      auto entry = m_elements.Find(id);
      if (entry != m_elements.End()) {
         entry->second->OnRender(gt);
      }
   }
}
} // namespace BIEngine
