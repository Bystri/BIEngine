#version 420 core
layout (location = 0) in vec4 vertex; // <vec2 pos, vec2 tex>

uniform mat4 uiProjection;

out vec2 TexCoords;


void main()
{
    gl_Position = uiProjection * vec4(vertex.xy, 0.0, 1.0);
    TexCoords = vertex.zw;
}
