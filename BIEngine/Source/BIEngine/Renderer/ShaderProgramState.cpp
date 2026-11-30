#include "ShaderProgramState.h"

namespace BIEngine {

ShaderProgramState::ShaderProgramState(const SharedPtr<ShaderProgram>& pShader)
   : m_pShaderProgram(pShader)
{
}

void ShaderProgramState::Use()
{
   m_pShaderProgram->Use();

   for (const auto& uniform : m_uniformBools) {
      m_pShaderProgram->SetBool(uniform.first, uniform.second);
   }

   for (const auto& uniform : m_uniformInts) {
      m_pShaderProgram->SetInteger(uniform.first, uniform.second);
   }

   for (const auto& uniform : m_uniformFloats) {
      m_pShaderProgram->SetFloat(uniform.first, uniform.second);
   }

   for (const auto& uniform : m_uniformVectors) {
      m_pShaderProgram->SetVector3f(uniform.first, uniform.second);
   }

   for (const auto& uniform : m_uniformMatricies) {
      m_pShaderProgram->SetMatrix4(uniform.first, uniform.second);
   }

   for (const auto& uniform : m_uniformColorsRgb) {
      m_pShaderProgram->SetColorRgb(uniform.first, uniform.second);
   }

   for (const auto& uniform : m_uniformColorsRgba) {
      m_pShaderProgram->SetColorRgba(uniform.first, uniform.second);
   }

   for (int i = 0; i < m_textures.Size(); ++i) {
      if (m_textures[i].second) {
         m_textures[i].second->Bind(m_textures[i].first);
      }
   }
}

void ShaderProgramState::SetBool(const String& name, bool value)
{
   m_uniformBools[name] = value;
}

void ShaderProgramState::SetInteger(const String& name, int value)
{
   m_uniformInts[name] = value;
}

void ShaderProgramState::SetFloat(const String& name, float value)
{
   m_uniformFloats[name] = value;
}

void ShaderProgramState::SetVector3f(const String& name, float x, float y, float z)
{
   m_uniformVectors[name] = glm::vec3(x, y, z);
}

void ShaderProgramState::SetVector3f(const String& name, const glm::vec3& vec)
{
   m_uniformVectors[name] = vec;
}

void ShaderProgramState::SetMatrix4(const String& name, const glm::mat4& mat)
{
   m_uniformMatricies[name] = mat;
}

void ShaderProgramState::SetColorRgb(const String& name, const ColorRgb& color)
{
   m_uniformColorsRgb[name] = color;
}

void ShaderProgramState::SetColorRgba(const String& name, const ColorRgba& color)
{
   m_uniformColorsRgba[name] = color;
}

void ShaderProgramState::AddTexture(int slotId, SharedPtr<Texture> pTexture)
{
   m_textures.PushBack({slotId, pTexture});
}

} // namespace BIEngine
