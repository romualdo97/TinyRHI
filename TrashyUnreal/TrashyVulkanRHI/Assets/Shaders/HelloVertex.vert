#version 450

#extension GL_EXT_nonuniform_qualifier : require

layout(set = 0, binding = 2) uniform ModelViewProjectionMatrices
{
    mat4 Projection;
    mat4 View;
    mat4 Model;
} uModelViewProjectionMatrices;

layout(set = 0, binding = 8) uniform InstanceMatrices
{
    mat4 Model;
} uInstanceMatrices[];

layout(location = 0) in vec2 InPosition;
layout(location = 1) in vec3 InVertexColor;
layout(location = 2) in vec2 InTextureCoord;

layout(location = 0) out vec3 OutVertexColor;
layout(location = 1) out vec2 OutTextureCoord;

void main()
{
    mat4 Transform;
    
    // Super bad and dumb, but outlines the power of non-uniform dynamic access
    if (gl_InstanceIndex == 0)
    {
        Transform = uModelViewProjectionMatrices.Projection *
            uModelViewProjectionMatrices.View *
            uModelViewProjectionMatrices.Model;
    }
    else
    {
        // gl_InstanceIndex - 1 because gl_InstanceIndex == 0 uses uModelViewProjectionMatrices
        // and subsequent instances use uInstanceMatrices... this code is dumbly unoptimal, but 
        // let's keep it that way just to test the descriptor indexing extension
        Transform = uInstanceMatrices[nonuniformEXT(gl_InstanceIndex - 1)].Model;
    }

    gl_Position = Transform * vec4(InPosition, 0.0, 1.0);
    OutVertexColor = InVertexColor;
    OutTextureCoord = InTextureCoord;

    // if (gl_InstanceIndex == 0)
    // {
    // }
}