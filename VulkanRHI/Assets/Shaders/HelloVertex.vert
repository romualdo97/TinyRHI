#version 450

layout(set = 0, binding = 2) uniform ModelViewProjectionMatrices
{
    mat4 Projection;
    mat4 View;
    mat4 Model;
} uModelViewProjectionMatrices;

layout(location = 0) in vec2 InPosition;
layout(location = 1) in vec3 InVertexColor;
layout(location = 2) in vec2 InTextureCoord;

layout(location = 0) out vec3 OutVertexColor;
layout(location = 1) out vec2 OutTextureCoord;

void main()
{
    mat4 Transform = uModelViewProjectionMatrices.Projection *
        uModelViewProjectionMatrices.View *
        uModelViewProjectionMatrices.Model;
    gl_Position = Transform * vec4(InPosition, 0.0, 1.0);
    OutVertexColor = InVertexColor;
    OutTextureCoord = InTextureCoord;
}