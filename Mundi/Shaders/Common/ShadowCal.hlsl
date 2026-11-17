Texture2D SpotShadowMap : register(t5);
SamplerComparisonState SpotShadowMapSampler : register(s5);

Texture2D DirectionalShadowMap : register(t6);
SamplerComparisonState DirectionalShadowMapSampler : register(s6);

float CalculateShadowFactor(float3 WorldPos, Texture2D Map, SamplerComparisonState Sampler)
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

	
	return Map.SampleCmpLevelZero(Sampler, NDCPos.xy, NDCPos.z);
}