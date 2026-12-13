// Foliage texture and shadow pass inputs
// 植被纹理与阴影阶段输入

Texture2D albedoTex : register(t0);
SamplerState samplerLinear : register(s0);

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 WorldPos : POSITION0;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

// Discard transparent foliage pixels in the shadow pass
// 在阴影阶段丢弃透明植被像素

void PS(PS_INPUT input)
{
    float4 albedo = albedoTex.Sample(
        samplerLinear, input.TexCoords);

    if (albedo.a < 0.5f)
    {
        discard;
    }
}