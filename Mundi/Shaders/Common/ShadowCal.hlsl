#define MAX_CSM_NUM 8

struct FViewportInfo
{
	float OffsetX;
	float OffsetY;

	float SizeX;
	float SizeY;
};
cbuffer CSMInfo : register(b5)
{
	row_major float4x4 CSMVPMatrix[MAX_CSM_NUM];
	FViewportInfo CSMViewportInfoList[MAX_CSM_NUM];
	float4 CSMDepthList[2];
	uint CSMNum;
}

Texture2D SpotShadowMap : register(t5);
SamplerComparisonState SpotShadowMapSampler : register(s5);

Texture2D DirectionalShadowMap : register(t6);
SamplerComparisonState DirectionalShadowMapSampler : register(s6);


float CalculateCSMShadowFactor(float3 ViewPos, float3 WorldPos)
{

	float4 ViewDepth = float4(ViewPos.z, ViewPos.z, ViewPos.z, ViewPos.z);
	float4 DepthPassNum = ViewDepth > CSMDepthList[0];
	if (CSMNum > 4)
	{
		DepthPassNum += ViewDepth > CSMDepthList[1];
	}
	float4 Identity = float4(1, 1, 1, 1);

	float CSMIndex = dot(DepthPassNum, Identity);
	float4 ClipPos = mul(float4(WorldPos, 1.0f), CSMVPMatrix[CSMIndex]);

	if (ClipPos.z < 0 || ClipPos.z > ClipPos.w ||
		ClipPos.x < -ClipPos.w || ClipPos.x > ClipPos.w ||
		ClipPos.y < -ClipPos.w || ClipPos.y > ClipPos.w)
	{
		return 1.0f;
	}

	float3 NDCPos = ClipPos.xyz / ClipPos.w;
	NDCPos.xy = (NDCPos.xy * float2(0.5f, -0.5f)) + 0.5f;

	float2 Uv = float2(CSMViewportInfoList[CSMIndex].OffsetX + CSMViewportInfoList[CSMIndex].SizeX * NDCPos.x,
		CSMViewportInfoList[CSMIndex].OffsetY + CSMViewportInfoList[CSMIndex].SizeY * NDCPos.y);

	return DirectionalShadowMap.SampleCmpLevelZero(DirectionalShadowMapSampler, Uv, NDCPos.z);
}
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