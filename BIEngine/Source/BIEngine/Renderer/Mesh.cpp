#include "Mesh.h"

#include <glad/glad.h>

namespace BIEngine {

Mesh::Mesh(DynamicArray<Vertex> vertices, DynamicArray<unsigned int> indices)
   : m_vertices(std::move(vertices)), m_indices(std::move(indices))
{
   if (!m_vertices.Empty()) {
      glm::vec3 minPosition = m_vertices[0].Position;
      glm::vec3 maxPosition = minPosition;
      for (const Vertex& vertex : m_vertices) {
         minPosition = glm::min(minPosition, vertex.Position);
         maxPosition = glm::max(maxPosition, vertex.Position);
      }
      m_localBounds.center = (minPosition + maxPosition) * 0.5f;
      m_localBounds.halfExtents = (maxPosition - minPosition) * 0.5f;
   }
   setupMesh();
}

void Mesh::setupMesh()
{
   glGenVertexArrays(1, &m_VAO);
   glGenBuffers(1, &m_VBO);
   glGenBuffers(1, &m_EBO);

   glBindVertexArray(m_VAO);

   glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
   glBufferData(GL_ARRAY_BUFFER, m_vertices.Size() * sizeof(Vertex), m_vertices.Data(), GL_STATIC_DRAW);

   glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
   glBufferData(GL_ELEMENT_ARRAY_BUFFER, m_indices.Size() * sizeof(unsigned int), m_indices.Data(), GL_STATIC_DRAW);

   // Позиции вершин
   glEnableVertexAttribArray(0);
   glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
   // Нормали вершин
   glEnableVertexAttribArray(1);
   glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(offsetof(Vertex, Normal)));

   // Координаты текстур вершин
   glEnableVertexAttribArray(2);
   glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(offsetof(Vertex, Tangent)));

   // Координаты текстур вершин
   glEnableVertexAttribArray(3);
   glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(offsetof(Vertex, TexCoords)));

   glBindVertexArray(0);
}
} // namespace BIEngine
