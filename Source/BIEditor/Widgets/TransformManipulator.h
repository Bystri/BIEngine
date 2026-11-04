#pragma once

#include <glm/glm.hpp>
#include "../../BIEngine/Actors/Actor.h"
#include "../../BIEngine/Math/Rect.h"

class TransformManipulator {
public:
   enum class Operation { Move, Rotate, Scale };
   void SetOperation(Operation operation) { if (!m_using) m_operation = operation; }
   void BeginFrame();
   void ShowToolbar();
   void Draw(const BIEngine::SharedPtr<BIEngine::Actor>& actor, const glm::mat4& view,
             const glm::mat4& projection, const BIEngine::Rect& viewport, bool allowInteraction);
   void EndFrame();
   void Cancel();

   bool IsUsing() const { return m_using; }
   bool IsOver() const { return m_over || m_using || m_waitForRelease; }

private:
   Operation m_operation = Operation::Move;
   bool m_worldSpace = true;
   bool m_using = false;
   bool m_over = false;
   bool m_drawn = false;
   bool m_waitForRelease = false;
   BIEngine::WeakPtr<BIEngine::Actor> m_dragActor;
   glm::mat4 m_startLocal{1.0f};
};
