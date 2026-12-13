
// Particle colour and transparency
// 粒子颜色与透明度

Texture2D spriteTex : register(t0);

SamplerState clampLinearSampler : register(s3);

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float4 Color : COLOR;
    float2 UV : TEXCOORD;
};

struct PSOutput
{
    float4 colour : SV_Target0;
    float4 normal : SV_Target1;
};

PSOutput PS(PS_INPUT input)
{
    PSOutput output;

    float4 tex = spriteTex.Sample(
        clampLinearSampler,
        input.UV);

    output.colour = float4(
        tex.rgb * input.Color.rgb,
        tex.a * input.Color.a);

    output.normal = float4(
        0.0f, 0.0f, 0.0f, 0.0f);

    return output;
}