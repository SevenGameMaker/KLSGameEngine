#version 450
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(push_constant) uniform MeshPushConstants { mat4 modelViewProjection; } pushData;
layout(location = 0) out vec3 normal;
void main()
{
    gl_Position = pushData.modelViewProjection * vec4(inPosition, 1.0);
    normal = inNormal;
}