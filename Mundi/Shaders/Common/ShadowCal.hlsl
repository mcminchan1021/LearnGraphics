Texture2D ShadowMap : register(t5);
SamplerComparisonState ShadowMapSampler : register(s5);

float CalculateShadowFactor(float3 WorldPos)
{
	float2 UV;
	float Depth;

	float4 ClipPos = mul(float4(WorldPos, 1.0f), LightVPMatrix);
	
	if (ClipPos.z < 0 || ClipPos.z > ClipPos.w ||
		ClipPos.x < -ClipPos.w || ClipPos.x > ClipPos.w ||
		ClipPos.y < -ClipPos.w || ClipPos.y > ClipPos.w)
	{
		return 1.0f;
	}

	float3 NDCPos = ClipPos.xyz / ClipPos.w;
	NDCPos.xy = (NDCPos.xy * float2(0.5f, -0.5f)) + 0.5f;

	
	return ShadowMap.SampleCmpLevelZero(ShadowMapSampler, NDCPos.xy, NDCPos.z);
}