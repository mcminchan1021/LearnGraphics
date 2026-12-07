#include "../Common/LightStructures.hlsl"
#include "../Common/LightingBuffers.hlsl"
#include "../Common/MVPConstantBuffer.hlsl"


struct PS_INPUT
{
    float4 Position : SV_POSITION; // 최종 클립 공간 좌표
    float2 TexCoord : TEXCOORD0; // 뷰포트에 매핑된 UV 좌표
};

float4 mainPS(PS_INPUT Input) : SV_TARGET
{
    float3 NDCPos = float3(Input.TexCoord.x * 2 - 1, 1 - 2 * Input.TexCoord.y, 1.0f);

    float4 ClipPos = mul(float4(NDCPos, 1.0f), InverseProjectionMatrix);
    ClipPos = ClipPos / ClipPos.w;
    float4 WorldPos = mul(ClipPos, InverseViewMatrix);

    float3 ViewDirection = normalize(WorldPos.xyz - CameraPosition);

    float3 HorizontalColor = float3(0.55f, 0.75f, 1.05f);
    float3 ZenithColor = float3(0.1f, 0.28f, 0.75f);
    float3 SkyColor = lerp(HorizontalColor, ZenithColor, pow(saturate(ViewDirection.z), 0.6));

    float AngularRadius = dot(ViewDirection, -DirectionalLight.Direction);

    float SunFactor = AngularRadius >= DirectionalLight.AngularRadius;

    return float4(SkyColor + SunFactor * DirectionalLight.Radiance * DirectionalLight.Color, 1);

}