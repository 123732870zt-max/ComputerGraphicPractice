
// Colour and normal textures
// 颜色、法线纹理

Texture2D colourTex : register(t0);
Texture2D normalTex : register(t1);

SamplerState clampLinearSampler : register(s3);

cbuffer postProcessBuffer : register(b0)
{
    float4 postParams;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 Texcoords : TEXCOORD;
};
// Sample scene textures and display debug views
// 采样场景纹理，显示调试视图
float4 PS(PS_INPUT input) : SV_TARGET
{
    float2 uv = input.Texcoords;

    int mode = (int) (postParams.x + 0.5f);

    float4 colour = colourTex.Sample(
        clampLinearSampler, uv);

    float4 nrm = normalTex.Sample(
        clampLinearSampler, uv);

    if (mode == 1)
    {
        return (nrm.a > 0.5f)
            ? float4(nrm.xyz * 0.5f + 0.5f, 1.0f)
            : float4(saturate(colour.rgb), 1.0f);
    }

    if (mode == 2)
    {
        return float4(saturate(colour.rgb), 1.0f);
    }

    if (mode == 3)
    {
        float3 col = saturate(colour.rgb);

        if (nrm.a > 0.5f)
        {
            float I = dot(
                col,
                float3(0.299f, 0.587f, 0.114f));

            float Iq = (I < 0.45f)
                ? 0.3f
                : ((I < 0.75f) ? 0.6f : 0.9f);

            col = col * (Iq / max(I, 0.02f));
        }

// Sample neighbouring normals
// 采样相邻法线
        float2 stepUV = postParams.yz;

        float4 tl = normalTex.Sample(
            clampLinearSampler,
            uv + float2(-stepUV.x, -stepUV.y));

        float4 tc = normalTex.Sample(
            clampLinearSampler,
            uv + float2(0.0f, -stepUV.y));

        float4 tr = normalTex.Sample(
            clampLinearSampler,
            uv + float2(stepUV.x, -stepUV.y));

        float4 ml = normalTex.Sample(
            clampLinearSampler,
            uv + float2(-stepUV.x, 0.0f));

        float4 mr = normalTex.Sample(
            clampLinearSampler,
            uv + float2(stepUV.x, 0.0f));

        float4 bl = normalTex.Sample(
            clampLinearSampler,
            uv + float2(-stepUV.x, stepUV.y));

        float4 bc = normalTex.Sample(
            clampLinearSampler,
            uv + float2(0.0f, stepUV.y));

        float4 br = normalTex.Sample(
            clampLinearSampler,
            uv + float2(stepUV.x, stepUV.y));

// Detect normal discontinuities and blend dark outlines
// 检测法线突变并混合深色轮廓
        
        float4 gx =
            -tl - 2.0f * ml - bl
            + tr + 2.0f * mr + br;

        float4 gy =
            -tl - 2.0f * tc - tr
            + bl + 2.0f * bc + br;

        float edge =
            length(gx.xyz)
            + length(gy.xyz)
            + (abs(gx.w) + abs(gy.w)) * 1.4f;

        float ink = smoothstep(
            postParams.w,
            postParams.w + 0.55f,
            edge);

        col = lerp(
            col,
            float3(0.03f, 0.03f, 0.04f),
            ink * 0.88f);

        return float4(saturate(col), 1.0f);
    }

    return float4(saturate(colour.rgb), 1.0f);
}