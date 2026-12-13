// Sample the sky texture
// 采样天空纹理

Texture2D skyTex : register(t0);

SamplerState samplerLinear : register(s0);

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 TexCoords : TEXCOORD;
};

struct PSOutput
{
    float4 colour : SV_Target0;
    float4 normal : SV_Target1;
};

PSOutput PS(PS_INPUT input)
{
    PSOutput output;

    float4 sky = skyTex.Sample(
        samplerLinear,
        input.TexCoords);

    output.colour = float4(sky.rgb, 1.0f);

    output.normal = float4(
        0.0f, 0.0f, 0.0f, 0.0f);

    return output;
}