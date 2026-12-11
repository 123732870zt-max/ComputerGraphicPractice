
// Static mesh vertex shader with world and inverse-transpose normal transform
// 静态网格顶点着色器与法线逆转置变换

cbuffer staticMeshBuffer : register(b0)
{
    float4x4 W;
    float4x4 W_InvTranspose;
    float4x4 VP;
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
    float3 WorldPos : POSITION0;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;
    float4 worldPos = mul(float4(input.Pos, 1.0f), W);
    output.WorldPos = worldPos.xyz;
    output.Pos = mul(worldPos, VP);

    output.Normal = mul(input.Normal, (float3x3) W_InvTranspose);
    output.Tangent.xyz = mul(input.Tangent.xyz, (float3x3) W);
    output.Tangent.w = input.Tangent.w;
    output.TexCoords = input.TexCoords;
    return output;
}