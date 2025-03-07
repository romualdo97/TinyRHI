#version 450

layout(set = 0, binding = 4) uniform sampler2D uMySampler;

layout(location = 0) in vec3 InVertextColor;
layout(location = 1) in vec2 InTextureCoord;

layout(location = 0) out vec4 OutColor;

void main()
{
    OutColor = vec4(0.25, 0.30, 0.90, 0);//texture(uMySampler, InTextureCoord); // vec4(InVertextColor, 1.0);
}