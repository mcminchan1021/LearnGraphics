cbuffer BloomConstants : register(b10)
{
	float2 TexelSize;
    float FilterRadius;
}

struct PS_INPUT
{
    float4 Position : SV_POSITION; // 최종 클립 공간 좌표
    float2 TexCoord : TEXCOORD0; // 뷰포트에 매핑된 UV 좌표
};

Texture2D PrevMipTex : register(t0);
SamplerState LinearClampSampler : register(s0);

float3 mainPS(PS_INPUT Input) : SV_Target
{
    return PrevMipTex.Sample(LinearClampSampler, Input.TexCoord).rgb;
}