#version 450
layout(location = 0) in vec3 normal;
layout(location = 0) out vec4 outColor;
void main()
{
    vec3 n = normalize(normal);
    float diffuse = max(dot(n, normalize(vec3(0.35, 0.8, 0.45))), 0.0);
    float light = 0.22 + 0.78 * diffuse;
    outColor = vec4(vec3(0.72, 0.48, 0.28) * light, 1.0);
}