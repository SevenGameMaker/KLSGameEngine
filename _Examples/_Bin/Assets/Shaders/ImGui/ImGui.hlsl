struct ImGuiPushConstants
{
    float2 scale;
    float2 translate;
};

[[vk::push_constant]]
ConstantBuffer<ImGuiPushConstants> pushConstants;

struct VSInput
{
    [[vk::location(0)]] float2 position : POSITION;
    [[vk::location(1)]] float2 uv : TEXCOORD0;
    [[vk::location(2)]] float4 color : COLOR0;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    output.position = float4(input.position * pushConstants.scale + pushConstants.translate, 0.0, 1.0);
    output.uv = input.uv;
    output.color = input.color;
    return output;
}

[[vk::binding(0, 0)]]
Texture2D fontTexture;
[[vk::binding(1, 0)]]
SamplerState fontSampler;

float4 PSMain(VSOutput input) : SV_TARGET
{
    return input.color * fontTexture.Sample(fontSampler, input.uv);
}
