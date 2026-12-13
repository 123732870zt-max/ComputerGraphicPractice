// Skinning constants and vertex data
// 蒙皮常量与顶点数据
cbuffer animatedMeshBuffer : register(b0)
{
    float4x4 W;
    float4x4 W_InvTranspose;
    float4x4 VP;
    float4x4 bones[256];
};

struct VS_INPUT
{
    float3 Pos : POSITION;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
    uint4 BoneIDs : BONEIDS;
    float4 BoneWeights : BONEWEIGHTS;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 WorldPos : POSITION0;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

// Blend bone transforms and project the vertex
// 混合骨骼变换，投影顶点
PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;

    float4x4 transform =
        bones[input.BoneIDs[0]] * input.BoneWeights[0];

    transform +=
        bones[input.BoneIDs[1]] * input.BoneWeights[1];

    transform +=
        bones[input.BoneIDs[2]] * input.BoneWeights[2];

    transform +=
        bones[input.BoneIDs[3]] * input.BoneWeights[3];

    float4 skinnedPos =
        mul(float4(input.Pos, 1.0f), transform);

    float4 worldPos = mul(skinnedPos, W);

    output.WorldPos = worldPos.xyz;
    output.Pos = mul(worldPos, VP);

    output.Normal = normalize(
        mul(
            mul(input.Normal, (float3x3) transform),
            (float3x3) W_InvTranspose));

    output.Tangent.xyz = normalize(
        mul(
            mul(input.Tangent.xyz, (float3x3) transform),
            (float3x3) W));

    output.Tangent.w = input.Tangent.w;

    output.TexCoords = input.TexCoords;

    return output;
}