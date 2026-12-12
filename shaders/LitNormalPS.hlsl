// Material textures and samplers
// 材质纹理与采样器
Texture2D albedoTex : register(t0);
Texture2D normalTex : register(t1);
Texture2D rmaxTex : register(t2);
Texture2D shadowMap : register(t8);

SamplerState samplerLinear : register(s0);
SamplerState noMipSampler : register(s1);
SamplerState shadowSampler : register(s2);

// Material and lighting parameters 
// 材质与光照参数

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

float4 SampleMat(Texture2D tex, float2 uv, bool useMips)
{
    return useMips ? tex.Sample(samplerLinear, uv)
                   : tex.Sample(noMipSampler, uv);
}

// Directional shadow mapping and 3x3 PCF 
// 平行光阴影映射与 3x3 PCF 过滤

float ComputeShadowPCF(float3 worldPos, float3 Ngeom, float3 lightDir)
{
    if (shadowParams.x < 0.5f)
        return 1.0f;

    float4 lightClip = mul(float4(worldPos, 1.0f), lightVP);

    float3 ndc = lightClip.xyz / max(lightClip.w, 1e-5f);

    float2 pTex = float2(
        ndc.x * 0.5f + 0.5f,
        -ndc.y * 0.5f + 0.5f);

    if (pTex.x < 0.0f || pTex.x > 1.0f ||
        pTex.y < 0.0f || pTex.y > 1.0f ||
        ndc.z >= 1.0f)
        return 1.0f;

    float bias = max(
        shadowParams.y * (1.0f - saturate(dot(Ngeom, lightDir))),
        shadowParams.y * 0.35f);

    float zSample = ndc.z - bias;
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

            lit += (zSample <= zShadowMap) ? 1.0f : 0.0f;
        }
    }

    return lit / 9.0f;
}

// Pixel shader entry and tangent-space basis 
// 像素着色器入口与切线空间基向量

PSOutput PS(PS_INPUT input)
{
    const float PI = 3.14159265f;
    PSOutput output;

    float2 uv = input.TexCoords * max(cameraPos.w, 0.01f);

    int mode = (int) (sunDir.w + 0.5f);
    bool useNormal = (lightParams.x > 0.5f);
    bool useMips = (sunColor.w > 0.5f);

    float3 normal = normalize(input.Normal);

    float3 tangent = input.Tangent.xyz
                   - dot(input.Tangent.xyz, normal) * normal;

    tangent = (length(tangent) > 1e-5f)
            ? normalize(tangent)
            : float3(1.0f, 0.0f, 0.0f);

    float3 binormal = normalize(cross(normal, tangent))
                    * input.Tangent.w;

    float3x3 TBN = float3x3(tangent, binormal, normal);
    
// Parallax occlusion mapping with 12 steps 
// 12 步视差遮蔽映射
    
    if (useNormal && shadowParams.w > 0.0001f)
    {
        float3 viewDirWorld = normalize(cameraPos.xyz - input.WorldPos);

        float3 viewDirTS = normalize(
            mul(viewDirWorld, transpose(TBN)));

        if (viewDirTS.z > 0.15f)
        {
            const int numSteps = 12;
            const float layerDepth = 1.0f / (float) numSteps;

            float2 rayStep =
                (viewDirTS.xy / max(viewDirTS.z, 0.25f))
                * shadowParams.w * layerDepth;

            float2 dx = ddx(uv);
            float2 dy = ddy(uv);

            float2 currentTexCoords = uv;
            float currentDepth = 0.0f;

            float sampledDepth = 1.0f - normalTex.SampleGrad(
                samplerLinear, currentTexCoords, dx, dy).a;

            float prevDepth = sampledDepth;

            [loop]
            for (int i = 0; i < numSteps; ++i)
            {
                if (currentDepth >= sampledDepth)
                    break;

                prevDepth = sampledDepth;

                currentTexCoords -= rayStep;
                currentDepth += layerDepth;

                sampledDepth = 1.0f - normalTex.SampleGrad(
                    samplerLinear, currentTexCoords, dx, dy).a;
            }

            float afterDepth = sampledDepth - currentDepth;

            float beforeDepth =
                prevDepth - (currentDepth - layerDepth);

            float weight = saturate(
                afterDepth / max(afterDepth - beforeDepth, 1e-4f));

            uv = lerp(
                currentTexCoords,
                currentTexCoords + rayStep,
                weight);
        }
    }
    
// World-space normal mapping and debug views 
// 世界空间法线贴图与调试视图
    
    float3 N = normal;

    if (useNormal)
    {
        float3 mapNormal =
            SampleMat(normalTex, uv, useMips).xyz * 2.0f - 1.0f;

        mapNormal.xy *= lightParams.z;

        mapNormal = normalize(mapNormal);

        N = normalize(mul(mapNormal, TBN));
    }

    output.normal = float4(N, 1.0f);

    if (mode == 1)
    {
        output.colour = float4(N * 0.5f + 0.5f, 1.0f);
        return output;
    }

    if (mode == 2)
    {
        output.colour = float4(
            frac(uv.x), frac(uv.y), 0.15f, 1.0f);

        return output;
    }
    
    
// Lambert diffuse lighting and colour
// Lambert 漫反射光照与颜色
    
    
    float3 albedo =
        SampleMat(albedoTex, uv, useMips).rgb * baseColor.rgb;

    float ao = lerp(
        0.45f,
        1.0f,
        saturate(SampleMat(rmaxTex, uv, useMips).b));

    float3 lightDir = normalize(sunDir.xyz);

    float shadow = ComputeShadowPCF(
        input.WorldPos, normal, lightDir);

    float3 sunDiffuse =
        (albedo / PI)
        * sunColor.rgb
        * max(dot(N, lightDir), 0.0f)
        * shadow;

    float3 toPoint = pointLightPos.xyz - input.WorldPos;

    float dist = length(toPoint);

    float3 pointDir = toPoint / max(dist, 1e-4f);

    float falloff = 1.0f / (dist * dist + 1.0f);

    float3 pointDiffuse =
        (albedo / PI)
        * (pointLightColor.rgb * lightParams.w * falloff)
        * max(dot(N, pointDir), 0.0f);

    float3 finalColor =
        albedo * ambientColor.rgb * ao
        + sunDiffuse
        + pointDiffuse;

    output.colour = float4(finalColor, 1.0f);

    return output;
}
