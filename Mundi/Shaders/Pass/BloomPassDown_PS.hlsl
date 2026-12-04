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

Texture2D<float3> PrevMipTex : register(t0);
SamplerState LinearClampSampler : register(s0);

float3 mainPS(PS_INPUT Input) : SV_Target
{
    // 13Tap 이유: 1tap하면 점광원의 경우 중심부만 사각형으로 밝고 각진게 티가 남. 뭉개주는 역할
    // 무엇보다 가장 큰 문제는 1tap하면 카메라 움직일 때 블룸차이가 ㅈㄴ 심하게 남.
    float x = TexelSize.x;
    float y = TexelSize.y;
    float3 Center = PrevMipTex.Sample(LinearClampSampler, Input.TexCoord).rgb;

    float3 FirstSquare0 = PrevMipTex.Sample(LinearClampSampler, Input.TexCoord + TexelSize).rgb;
    float3 FirstSquare1 = PrevMipTex.Sample(LinearClampSampler, Input.TexCoord - TexelSize).rgb;
    float3 FirstSquare2 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x + x, Input.TexCoord.y - y)).rgb;
    float3 FirstSquare3 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x - x, Input.TexCoord.y + y)).rgb;

    float3 SecondFar0 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x - 2*x, Input.TexCoord.y)).rgb;
    float3 SecondFar1 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x + 2*x, Input.TexCoord.y)).rgb;
    float3 SecondFar2 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x, Input.TexCoord.y + 2*y)).rgb;
    float3 SecondFar3 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x, Input.TexCoord.y - 2*y)).rgb;
    float3 MostFar0 = PrevMipTex.Sample(LinearClampSampler, Input.TexCoord + 2 * TexelSize).rgb;
    float3 MostFar1 = PrevMipTex.Sample(LinearClampSampler, Input.TexCoord - 2 * TexelSize).rgb;
    float3 MostFar2 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x + 2 * x, Input.TexCoord.y - 2 * y)).rgb;
    float3 MostFar3 = PrevMipTex.Sample(LinearClampSampler, float2(Input.TexCoord.x - 2 * x, Input.TexCoord.y + 2 * y)).rgb;

        float3 Output = (Center + FirstSquare0 + FirstSquare1 + FirstSquare2 + FirstSquare3) * 0.125 +
        (SecondFar0 + SecondFar1 + SecondFar2 + SecondFar3) * 0.0625 +
        (MostFar0 + MostFar1 + MostFar2 + MostFar3) * 0.03125;
    return Output;
}