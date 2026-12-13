// Instance transforms and wind parameters
// 实例变换与风力参数

cbuffer instancedVSBuffer : register(b0)
{
    float4x4 VP;
    float4 windParams;
};

struct VS_INPUT
{
    float3 Pos : POSITION;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;

    float4x4 World : WORLD;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 WorldPos : POSITION0;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

// World-space transformation
// 世界空间变换

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;

    float4 worldPos = mul(
        float4(input.Pos, 1.0f),
        input.World);

    if (windParams.y > 0.0001f)
    {
        float h = (windParams.w >= 0.0f)
            ? saturate((worldPos.y - windParams.w) / 3.5f)
            : saturate(1.0f - input.TexCoords.y);

        float phase =
            windParams.x * windParams.z
            + worldPos.x * 0.28f
            + worldPos.z * 0.22f;

        float gust =
            sin(phase) * 0.7f
            + sin(phase * 2.1f + 1.3f) * 0.3f;

        float disp =
            gust * windParams.y * (h * h);

        worldPos.x += disp;
        worldPos.z += disp * 0.50f;
    }

    // Projection and tangent frame
    // 投影与切线坐标系

    output.WorldPos = worldPos.xyz;

    output.Pos = mul(worldPos, VP);

    output.Normal = normalize(
        mul(input.Normal, (float3x3) input.World));

    output.Tangent.xyz = normalize(
        mul(input.Tangent.xyz, (float3x3) input.World));

    output.Tangent.w = input.Tangent.w;

    output.TexCoords = input.TexCoords;

    return output;
}
