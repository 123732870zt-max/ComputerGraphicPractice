// Gerstner wave
cbuffer waterVSBuffer : register(b0)
{
    float4x4 W;
    float4x4 VP;
    float4 waveParams;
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
    float2 TexCoords : TEXCOORD;
};

void AddGerstnerWave(
    float2 p0,
    float t,
    float2 dir,
    float A,
    float wavelength,
    inout float3 deltaP,
    inout float2 gradH,
    inout float normalYSub)
{
    float2 d = normalize(dir);

    float kMag = 6.2831853f / wavelength;

    float2 k = d * kMag;

    float w = sqrt(9.8f * kMag);

    float theta = dot(k, p0) - w * t;

    float s = sin(theta);
    float c = cos(theta);

    deltaP.x += -A * d.x * c;
    deltaP.y += A * s;
    deltaP.z += -A * d.y * c;

    gradH += A * k * c;

    normalYSub += A * kMag * s;
}

// Animate the water grid

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;

    float4 baseWorld = mul(
        float4(input.Pos, 1.0f),
        W);

    float2 edgeDist = min(
        input.TexCoords,
        1.0f - input.TexCoords);

    float edgeMask = smoothstep(
        0.0f,
        0.14f,
        min(edgeDist.x, edgeDist.y));

    float3 deltaP = float3(0.0f, 0.0f, 0.0f);

    float2 gradH = float2(0.0f, 0.0f);

    float normalYSub = 0.0f;

    float t = waveParams.x;

    float scale = waveParams.y * edgeMask;

    AddGerstnerWave(
        baseWorld.xz,
        t,
        float2(0.85f, 0.52f),
        0.028f * scale,
        1.50f,
        deltaP,
        gradH,
        normalYSub);

    AddGerstnerWave(
        baseWorld.xz,
        t,
        float2(-0.55f, 0.84f),
        0.018f * scale,
        1.00f,
        deltaP,
        gradH,
        normalYSub);

    AddGerstnerWave(
        baseWorld.xz,
        t,
        float2(0.30f, -0.95f),
        0.012f * scale,
        0.68f,
        deltaP,
        gradH,
        normalYSub);

    float4 worldPos = float4(
        baseWorld.xyz + deltaP,
        1.0f);

    output.WorldPos = worldPos.xyz;

    output.Pos = mul(worldPos, VP);

    output.Normal = normalize(float3(
        -gradH.x,
        max(1.0f - normalYSub, 0.25f),
        -gradH.y));

    output.TexCoords = input.TexCoords;

    return output;
}