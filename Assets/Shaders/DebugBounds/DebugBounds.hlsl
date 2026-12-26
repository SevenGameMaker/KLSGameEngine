struct DebugBoundsPushConstants
{
    column_major float4x4 viewProjection;
};

[[vk::push_constant]]
ConstantBuffer<DebugBoundsPushConstants> pushConstants;

struct VSInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float4 color : COLOR0;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    output.position = mul(pushConstants.viewProjection, float4(input.position, 1.0));
    output.color = input.color;
    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    return input.color;
}
