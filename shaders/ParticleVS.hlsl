
cbuffer particleVSBuffer : register(b0)
{
    float4x4 VP;
    float4 camPos;
    float4 camUp;
};

struct VS_INPUT
{
    float3 Center : POSITION;
    float Size : PSIZE;
    float4 Color : COLOR;
    float2 Offset : TEXCOORD0;
    float2 UV : TEXCOORD1;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float4 Color : COLOR;
    float2 UV : TEXCOORD;
};

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;

    float3 viewDir = normalize(
        camPos.xyz - input.Center);

    float3 Right = normalize(
        cross(camUp.xyz, viewDir));

    float3 newUp = normalize(
        cross(viewDir, Right));

    float3 offset =
        (input.Offset.x * Right +
         input.Offset.y * newUp) * input.Size;

    float3 worldPosition =
        input.Center + offset;

    output.Pos = mul(
        float4(worldPosition, 1.0f),
        VP);

    output.Color = input.Color;

    output.UV = input.UV;

    return output;
}