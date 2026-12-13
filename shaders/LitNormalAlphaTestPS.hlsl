// Foliage textures and material parameters
// 植被纹理与材质参数

Texture2D albedoTex : register(t0);
Texture2D normalTex : register(t1);
Texture2D rmaxTex : register(t2);
Texture2D shadowMap : register(t8);

SamplerState samplerLinear : register(s0);
SamplerState noMipSampler : register(s1);
SamplerState shadowSampler : register(s2);

cbuffer materialBuffer : register(b0)
{
    float4 baseColor;
    float4 sunDir;
    float4 cameraPos;
    float4 pointLightPos;
    float4 lightParams;
    float4 sunColor;
    float4 ambientColor;
    float4 pointLightColor;
    float4x4 lightVP;
    float4 shadowParams;
    float foliageClipRadius;
};

// Pixel shader inputs, outputs and MIP sampling
// 像素着色器输入输出与 MIP 采样

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float3 WorldPos : POSITION0;
    float3 Normal : NORMAL;
    float4 Tangent : TANGENT;
    float2 TexCoords : TEXCOORD;
};

struct PSOutput
{
    float4 colour : SV_Target0;
    float4 normal : SV_Target1;
};

float4 SampleTex(
    Texture2D tex,
    float2 uv,
    bool useMips)
{
    return useMips
        ? tex.Sample(samplerLinear, uv)
        : tex.Sample(noMipSampler, uv);
}

// Foliage shadow mapping 


float ComputeShadowPCF(float3 worldPos)
{
    if (shadowParams.x < 0.5f)
        return 1.0f;

    float4 lightClip = mul(
        float4(worldPos, 1.0f),
        lightVP);

    float3 ndc =
        lightClip.xyz / max(lightClip.w, 1e-5f);

    float2 pTex = float2(
        ndc.x * 0.5f + 0.5f,
        -ndc.y * 0.5f + 0.5f);

    if (pTex.x < 0.0f || pTex.x > 1.0f ||
        pTex.y < 0.0f || pTex.y > 1.0f ||
        ndc.z >= 1.0f)
        return 1.0f;

    float zSample =
        ndc.z - shadowParams.y * 1.2f;

    float lit = 0.0f;

    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            float zShadowMap = shadowMap.Sample(
                shadowSampler,
                pTex + float2(x, y) * shadowParams.z).r;

            lit += (zSample <= zShadowMap)
                ? 1.0f : 0.0f;
        }
    }

    return lerp(0.35f, 1.0f, lit / 9.0f);
}

// Alpha testing for leaves and grass
// 树叶与草叶的透明度测试

PSOutput PS(PS_INPUT input)
{
    const float PI = 3.14159265f;

    PSOutput output;

    float2 uv =
        input.TexCoords * max(cameraPos.w, 0.01f);

    bool useMips = (sunColor.w > 0.5f);

    float4 tex = SampleTex(
        albedoTex, uv, useMips);

    if (tex.a < 0.5f)
    {
        discard;
    }
    if (foliageClipRadius > 0.0f)
    {
        float3 offset = input.WorldPos - cameraPos.xyz;

        if (dot(offset, offset) <
        foliageClipRadius * foliageClipRadius)
            discard;
    }

    // Normal mapping and debug views
    // 法线贴图与调试视图

    int mode = (int) (sunDir.w + 0.5f);

    float3 normal = normalize(input.Normal);

    float3 tangent =
        input.Tangent.xyz
        - dot(input.Tangent.xyz, normal) * normal;

    tangent = (length(tangent) > 1e-5f)
        ? normalize(tangent)
        : float3(1.0f, 0.0f, 0.0f);

    float3 binormal =
        normalize(cross(normal, tangent))
        * input.Tangent.w;

    float3x3 TBN = float3x3(
        tangent, binormal, normal);

    float3 N = normal;

    if (lightParams.x > 0.5f)
    {
        float3 mapNormal =
            SampleTex(normalTex, uv, useMips).xyz
            * 2.0f - 1.0f;

        mapNormal.xy *= lightParams.z;

        mapNormal = normalize(mapNormal);

        N = normalize(mul(mapNormal, TBN));
    }

    output.normal = float4(N, 1.0f);

    if (mode == 1)
    {
        output.colour =
            float4(N * 0.5f + 0.5f, 1.0f);

        return output;
    }

    if (mode == 2)
    {
        output.colour = float4(
            frac(uv.x),
            frac(uv.y),
            0.15f,
            1.0f);

        return output;
    }


    float3 albedo =
        tex.rgb * baseColor.rgb;

    float ao = lerp(
        0.55f,
        1.0f,
        saturate(SampleTex(rmaxTex, uv, useMips).b));

    float shadow =
        ComputeShadowPCF(input.WorldPos);

    float3 lightDir = normalize(sunDir.xyz);

    float NdotL =
        abs(dot(N, lightDir)) * shadow;

    float3 sunDiffuse =
        (albedo / PI)
        * sunColor.rgb
        * NdotL;

    float3 toPoint =
        pointLightPos.xyz - input.WorldPos;

    float dist = length(toPoint);

    float falloff =
        1.0f / (dist * dist + 1.0f);

    float3 pointDiffuse =
        (albedo / PI)
        * (pointLightColor.rgb * lightParams.w * falloff)
        * 0.65f;

    float3 finalColor =
        albedo * ambientColor.rgb * ao
        + sunDiffuse
        + pointDiffuse;

    output.colour = float4(finalColor, 1.0f);

    return output;
}
