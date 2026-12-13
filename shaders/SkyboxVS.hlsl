
// Project the sky dome
// 将天空球投影

cbuffer skyboxVSBuffer : register(b0)
{
    float4x4 VP_NoTrans;
};

struct VS_INPUT
{
    float3 Pos : POSITION;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 TexCoords : TEXCOORD;
};

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;

    float4 clipPos = mul(
        float4(input.Pos, 1.0f),
        VP_NoTrans);

    output.Pos = clipPos.xyww;

    output.TexCoords = input.TexCoords;

    return output;
}