#pragma once

#include "Vector.h"

namespace BIEngine {

class Rect {
public:
   Rect(const Vector2& min, const Vector2& max)
      : m_min(min), m_max(max)
   {
   }

   void ContainPoint(const Vector2& point);
   void ContainRect(const Rect& other);

   bool IsPointInside(const Vector2& point) const;
   bool IsPointInside(const Vector2& point, float extraRadius) const;

   void Translate(const Vector2& vec);

   void Grow(float radius);
   void Grow(float left, float right, float top, float bottom);

   const Vector2 GetMin() const { return m_min; }

   const Vector2 GetMax() const { return m_max; }

   float GetWidth() const { return m_max.x - m_min.x; }

   float GetHeight() const { return m_max.y - m_min.y; }

private:
   Vector2 m_min;
   Vector2 m_max;
};

} // namespace BIEngine