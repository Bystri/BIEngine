#pragma once

#include <cstdint>
#include <glm/glm.hpp>

#include "../StdLib/HashMap.h"
#include "../StdLib/String.h"
#include "../Utilities/GameTimer.h"

namespace BIEngine {

class TextRenderer;

class IElementUI {
   friend class UserInterface;

public:
   virtual ~IElementUI() = default;
   void SetVisible(bool visible) { m_visible = visible; }
   bool IsVisible() const { return m_visible; }
   // Normalized viewport anchor; coordinates remain offsets in canvas units.
   void SetAnchor(const glm::vec2& anchor) { m_anchor = anchor; }
   void SetPivot(const glm::vec2& pivot) { m_pivot = pivot; }

   void SetCoord(float x, float y, float scale)
   {
      m_x = x;
      m_y = y;
      m_scale = scale;
   }

   float GetX() const { return m_x; }

   float GetY() const { return m_y; }

   float GetScale() const { return m_scale; }

   virtual void OnRender(const GameTimer& gt) = 0;

protected:
   // Только UserInterface класс может создавать и удалять элементы интерфейса
   explicit IElementUI(int id)
      : m_id(id), m_x(0.0f), m_y(0.0f), m_scale(0.0f) {}

protected:
   int m_id;

   float m_x;
   float m_y;
   float m_scale;
   glm::vec2 m_anchor{0.0f};
   glm::vec2 m_pivot{0.0f};
   bool m_visible = true;
};

class Text : public IElementUI {
   friend class UserInterface;

public:
   void SetText(const String& text) { m_text = text; }
   void SetColor(const glm::vec3& color) { m_color = color; }
   void SetShadow(const glm::vec2& offset, const glm::vec3& color)
   {
      m_shadowOffset = offset;
      m_shadowColor = color;
   }

   virtual void OnRender(const GameTimer& gt);

private:
   Text(int id, TextRenderer& renderer);

private:
   String m_text;
   TextRenderer& m_renderer;
   glm::vec3 m_color{1.0f};
   glm::vec2 m_shadowOffset{0.0f};
   glm::vec3 m_shadowColor{0.0f};
};

class UserInterface {
public:
   UserInterface();
   ~UserInterface();
   UserInterface(const UserInterface& orig) = delete;
   UserInterface& operator=(const UserInterface& rhs) = delete;

   bool Init(uint32_t width, uint32_t height);
   void Resize(int width, int height);
   // Zero keeps legacy pixel coordinates. Otherwise scale uniformly to fit.
   void SetReferenceResolution(float width, float height);
   void Shutdown();

   int CreateStatic(float x, float y, float scale, const String& text);
   Text* GetStatic(int id);

   void OnRender(const GameTimer& gt);

private:
   // Хранит ID, который будет присвоен следующему элементу
   int m_nextId;

   HashMap<int, IElementUI* const> m_elements;
   TextRenderer* m_textRenderer = nullptr;
};

} // namespace BIEngine
