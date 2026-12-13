// Water textures and lighting inputs
// 水面纹理与光照输入

Texture2D waterNormalTex : register(t0);

SamplerState samplerLinear : register(s0);

cbuffer waterPSBuffer : register(b0)
{
    float4 cameraPos;
    float4 sunDir;
    float4 sunColor;
    float4 skyZenith;
    float4 skyHorizon;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 WorldPos : POSITION0;
    float3 Normal : NORMAL;
    float2 TexCoords : TEXCOORD;
};

struct PSOutput
{
    float4 colour : SV_Target0;
    float4 normal : SV_Target1;
};


// Water ripples, lighting and sky reflection
// 水面涟漪，光照与天空反射


PSOutput PS(PS_INPUT input)
{
    const float PI = 3.14159265f;

    PSOutput output;

    float time = cameraPos.w;

    float3 V = normalize(
        cameraPos.xyz - input.WorldPos);

    float3 Nwave = normalize(input.Normal);

    float2 uv1 =
        input.TexCoords * float2(3.2f, 2.4f) +
        float2(time * 0.045f, time * 0.028f);

    float2 uv2 =
        input.TexCoords * float2(4.6f, 3.6f) +
        float2(-time * 0.032f, time * 0.052f);

    float3 n1 = waterNormalTex.Sample(
        samplerLinear, uv1).xyz * 2.0f - 1.0f;

    float3 n2 = waterNormalTex.Sample(
        samplerLinear, uv2).xyz * 2.0f - 1.0f;

    float3 ripple = normalize(float3(
        (n1.xy + n2.xy) * 0.28f,
        1.0f));

    float3 N = normalize(float3(
        Nwave.x + ripple.x,
        Nwave.y,
        Nwave.z + ripple.y));

    float3 R = reflect(-V, N);

    float3 skyReflect = lerp(
        skyHorizon.rgb,
        skyZenith.rgb,
        saturate(R.y));

    float3 Lsun = normalize(sunDir.xyz);

    float3 waterTint = float3(
        0.06f, 0.24f, 0.32f);

    float3 waterBody =
        waterTint * 0.35f +
        (waterTint / PI) *
        sunColor.rgb *
        max(dot(N, Lsun), 0.0f);

    float edgeFactor =
        1.0f - saturate(dot(N, V));

    float reflectWeight = saturate(
        0.25f + 0.65f * edgeFactor);

    float sunGlint = smoothstep(
        0.96f,
        0.995f,
        saturate(dot(R, Lsun))) * 0.55f;

    float3 col =
        lerp(waterBody, skyReflect, reflectWeight) +
        sunColor.rgb * (sunGlint / PI);

    float2 edgeDist = min(
        input.TexCoords,
        1.0f - input.TexCoords);

    float rimAlpha = smoothstep(
        0.0f,
        0.08f,
        min(edgeDist.x, edgeDist.y));

    float alpha = saturate(
        lerp(0.62f, 0.90f, edgeFactor)) * rimAlpha;

    output.colour = float4(col, alpha);

    output.normal = float4(N, 1.0f);

    return output;
}
