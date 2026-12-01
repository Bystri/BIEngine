#version 420 core

#define PI 3.14159265359
#define TWO_PI 2.0 * PI

in vec2 TexCoords;
out vec4 FragColor;

uniform sampler2D selectionMask;
uniform float outlineWidthPx;
uniform vec4 outlineColor;

void main()
{
   vec2 texelSize = 1.0 / vec2(textureSize(selectionMask, 0));
   float mask = texture(selectionMask, TexCoords).r;
   float expandedMask = mask;
   // A circular kernel avoids the square corners of a 3x3 dilation.
   const int directions = 16;
   for (int i = 0; i < directions; ++i) {
      float angle = TWO_PI * float(i) / float(directions);
      vec2 offset = vec2(cos(angle), sin(angle)) * outlineWidthPx * texelSize;
      expandedMask = max(expandedMask, texture(selectionMask, TexCoords + offset).r);
   }
   float alpha = clamp(expandedMask - mask, 0.0, 1.0) * outlineColor.a;
   // Premultiplied alpha preserves the scene outside the outline.
   FragColor = vec4(outlineColor.rgb * alpha, alpha);
}
