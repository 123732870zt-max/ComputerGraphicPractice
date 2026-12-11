
// Solid colour and F1 wireframe pixel shader
// 纯色与 F1 碰撞线框像素着色器

cbuffer linePSBuffer : register(b0)
{
    float4 lineColor;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
};

struct PSOutput
{
    float4 colour : SV_Target0;
    float4 normal : SV_Target1;
};

PSOutput PS(PS_INPUT input)
{
    PSOutput output;
    output.colour = lineColor;
    output.normal = float4(0.0f, 0.0f, 0.0f, 0.0f);
    return output;
}