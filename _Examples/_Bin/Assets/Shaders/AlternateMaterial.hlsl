
#include "HelloWorldCommon.hlsli"

[[vk::binding(0, 0)]] Texture2D<float4> meshTexture : register(t0, space0);
[[vk::binding(1, 0)]] SamplerState meshSampler : register(s0, space0);

// Vertex input locations:
// 0 = Position
// 1 = Normal
// 2 = UV
// 4-7 = Instance model matrix columns

struct VSInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;

#if KLS_INSTANCED
    [[vk::location(4)]] float4 modelColumn0 : TEXCOORD4;
    [[vk::location(5)]] float4 modelColumn1 : TEXCOORD5;
    [[vk::location(6)]] float4 modelColumn2 : TEXCOORD6;
    [[vk::location(7)]] float4 modelColumn3 : TEXCOORD7;
#endif
};

#if KLS_INSTANCED

struct MeshPushConstants
{
    column_major float4x4 viewProjection;
    float4 lightDirectionIntensity;
};

#else

struct MeshPushConstants
{
    column_major float4x4 modelViewProjection;
    column_major float3x3 normalMatrix;
    float4 lightDirectionIntensity;
};

#endif

[[vk::push_constant]]
ConstantBuffer<MeshPushConstants> pushConstants;

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float3 lightDirection : TEXCOORD2;
    float lightIntensity : TEXCOORD3;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;

#if KLS_INSTANCED

    // Reconstruct world position from instance matrix columns.
    const float4 world =
        input.modelColumn0 * input.position.x +
        input.modelColumn1 * input.position.y +
        input.modelColumn2 * input.position.z +
        input.modelColumn3;

    output.position = mul(pushConstants.viewProjection, world);

    // Cofactor matrix transforms normals correctly under non-uniform scale.
    const float3 c0 = input.modelColumn0.xyz;
    const float3 c1 = input.modelColumn1.xyz;
    const float3 c2 = input.modelColumn2.xyz;

    const float3 c1xc2 = cross(c1, c2);

    const float handedness = dot(c0, c1xc2) < 0.0 ? -1.0 : 1.0;

    output.normal = normalize(
        handedness *
        (
            c1xc2 * input.normal.x +
            cross(c2, c0) * input.normal.y +
            cross(c0, c1) * input.normal.z
        )
    );

#else

    output.position = mul(pushConstants.modelViewProjection, float4(input.position, 1.0) );
    output.normal = normalize(mul(pushConstants.normalMatrix, input.normal)
    );

#endif

    output.uv = input.uv;
    output.lightDirection = normalize(pushConstants.lightDirectionIntensity.xyz);
    output.lightIntensity = pushConstants.lightDirectionIntensity.w;
    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    const float4 albedo = meshTexture.Sample(meshSampler, input.uv);

    const float diffuse = max(dot(normalize(input.normal), normalize(input.lightDirection)), 0.0);

    const float lighting = 0.05 + input.lightIntensity * diffuse;

    //return float4(1,0,0,1);
    return float4(albedo.rgb * float3(1.0, 0.35, 0.35) * lighting, albedo.a);
}
