// Debug AABB wireframe vertex shader 
// AABB 调试线框顶点着色器

cbuffer lineVSBuffer : register(b0)
{
    float4x4 W;
    float4x4 VP;
};

struct VS_INPUT
{
    float3 Pos : POSITION;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
};

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;
    float4 worldPos = mul(float4(input.Pos, 1.0f), W);
    output.Pos = mul(worldPos, VP);
    return output;
}