#include "../Common/MVPConstantBuffer.hlsl"

struct VS_INPUT
{
	float3 Position : POSITION;
};

float4 mainVS(VS_INPUT Input) : SV_POSITION
{
	float4 WorldPos = mul(float4(Input.Position, 1.0f), WorldMatrix);

	float4 Output = mul(WorldPos, LightVPMatrix);

	return Output;
}
