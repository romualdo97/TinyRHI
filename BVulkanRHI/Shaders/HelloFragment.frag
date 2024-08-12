#version 450

layout(location = 0) in vec3 InVertextColor;
layout(location = 0) out vec4 OutColor;

void main()
{
    OutColor = InVertextColor;
}