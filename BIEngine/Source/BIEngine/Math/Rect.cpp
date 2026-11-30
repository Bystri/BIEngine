#include "Rect.h"

namespace BIEngine
{

    void Rect::ContainPoint(const Vector2& point)
    {
        if (point.x < m_min.x) {
            m_min.x = point.x;
        }

        if (point.x > m_max.x) {
            m_max.x = point.x;
        }

        if (point.y < m_min.y) {
            m_min.y = point.y;
        }

        if (point.y > m_max.y) {
            m_max.y = point.y;
        }
    }

    void Rect::ContainRect(const Rect& other)
    {
        if (other.m_min.x < m_min.x) {
            m_min.x = other.m_min.x;
        }

        if (other.m_max.x > m_max.x) {
            m_max.x = other.m_max.x;
        }

        if (other.m_min.y < m_min.y) {
            m_min.y = other.m_min.y;
        }

        if (other.m_max.y > m_max.y) {
            m_max.y = other.m_max.y;
        }
    }

    bool Rect::IsPointInside(const Vector2& point) const
    {
        return point.x >= m_min.x &&
            point.x <= m_max.x &&
            point.y >= m_min.y &&
            point.y <= m_max.y;
    }

    bool Rect::IsPointInside(const Vector2& point, float extraRadius) const
    {
        return point.x >= m_min.x - extraRadius &&
            point.x <= m_max.x + extraRadius &&
            point.y >= m_min.y - extraRadius &&
            point.y <= m_max.y + extraRadius;
    }

    void Rect::Translate(const Vector2& vec)
    {
        m_min += vec;
        m_max += vec;
    }

    void Rect::Grow(float radius)
    {
        m_min -= radius;
        m_max -= radius;
    }

    void Rect::Grow(float left, float right, float top, float bottom)
    {
        m_min.x -= left;
        m_min.y -= bottom;
        m_max.x += right;
        m_max.y += top;
    }

}