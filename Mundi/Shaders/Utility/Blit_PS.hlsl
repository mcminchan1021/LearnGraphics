Texture2D SourceTexture : register(t0);
Texture2D BloomTexture : register(t1);
SamplerState PointSampler : register(s0);
SamplerState LinearClampSampler : register(s1);

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 TexCoord : TEXCOORD0;
};

float3 ACESFilm(float3 x)
{
    float a = 2.51f;
    float b = 0.03f;
    float c = 2.43f;
    float d = 0.59f;
    float e = 0.14f;
    return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

float4 mainPS(PS_INPUT In) : SV_TARGET
{
    // 입력 텍스처의 UV 좌표 위치에서 색상을 그대로 샘플링하여 반환
    float3 Output = lerp(SourceTexture.Sample(PointSampler, In.TexCoord).rgb, BloomTexture.Sample(LinearClampSampler, In.TexCoord).rgb, 0.05f);

    float Exposure = 1.0f;
    Output *= Exposure;
    return float4(ACESFilm(Output),1.0f);

}