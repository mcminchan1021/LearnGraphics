//================================================================================================
// Filename:      UberLit.hlsl
// Description:   오브젝트 표면 렌더링을 위한 기본 Uber 셰이더.
//                Extends StaticMeshShader with full lighting support (Gouraud, Lambert, Phong)
//================================================================================================


// 주의: SPECULAR_COLOR 매크로에서 사용하므로 include 전에 정의 필요
struct FMaterial
{
    float4 Albedo;        

    float3 EmissiveColor;       // Ke - 자체발광 색상
    float Roughness;

    float3 TransmissionFilter;  // Tf - 투과 필터 색상
    float Transparency;         // Tr or d - 투명도 (0=불투명, 1=투명)

    float Metalic;
};


// b3: ColorBuffer (PS) - 색상 블렌딩/lerp용
cbuffer ColorBuffer : register(b3)
{
    float4 LerpColor;   // 블렌드할 색상 (알파가 블렌드 양 제어)
    uint UUID;
};

cbuffer PixelConstBuffer : register(b4)
{
    FMaterial Material;         // 64 bytes
    uint bHasMaterial;          // 4 bytes (HLSL)
    uint bHasTexture;           // 4 bytes (HLSL)
    uint bHasNormalTexture;
};


// --- 공통 조명 시스템 include ---
#include "../Common/LightStructures.hlsl"
#include "../Common/LightingBuffers.hlsl"
#include "../Common/LightingCommon.hlsl"
#include "../Common/MVPConstantBuffer.hlsl"
#include "../common/ShadowCal.hlsl"


Texture2D AlbedoTexture : register(t0);
Texture2D NormalTexture : register(t1);
SamplerState AlbedoTextureSampler : register(s0);
SamplerState NormalTextureSampler : register(s1);

// --- 셰이더 입출력 구조체 ---
struct VS_INPUT
{
    float3 Position : POSITION;
    float3 Normal : Normal0;
    float2 TexCoord : TEXCOORD0;
    float4 Tangent : TANGENT0;
    float4 Color : COLOR;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float3 WorldPos : POSITION;     // World position for per-pixel lighting
    float3 ViewPos : VIEWPOSITION;
    float3 Normal : Normal0;
    float4 Tangent : TANGENT0;
    float4 Color : COLOR;
    float2 TexCoord : TEXCOORD0;
};

struct PS_OUTPUT
{
    float4 Color : SV_Target0;
    uint UUID : SV_Target1;
};


PS_INPUT mainVS(VS_INPUT Input)
{
    PS_INPUT Out;

    // 위치를 월드 공간으로 먼저 변환
    float4 worldPos = mul(float4(Input.Position, 1.0f), WorldMatrix);
    Out.WorldPos = worldPos.xyz;

    // 뷰 공간으로 변환
    float4 viewPos = mul(worldPos, ViewMatrix);

    Out.ViewPos = viewPos.xyz;
    // 최종적으로 클립 공간으로 변환
    Out.Position = mul(viewPos, ProjectionMatrix);

    // 노멀을 월드 공간으로 변환
    // 비균등 스케일에서 올바른 노멀 변환을 위해 WorldInverseTranspose 사용
    // 노멀 벡터는 transpose(inverse(WorldMatrix))로 변환됨
    float3 worldNormal = normalize(mul(Input.Normal, (float3x3) WorldInverseTranspose));
    Out.Normal = worldNormal;
    float3 Tangent = normalize(mul(Input.Tangent.xyz, (float3x3) WorldMatrix));
    Out.Tangent = float4(Tangent, Input.Tangent.w);

    Out.TexCoord = Input.TexCoord;

    Out.Color = Input.Color;

    return Out;
}


PS_OUTPUT mainPS(PS_INPUT Input)
{
    PS_OUTPUT Output;
    Output.UUID = UUID;
    
    float2 uv = Input.TexCoord;

    // 알베도 텍스처 없으면 흰색 바인딩 하면 됨
    float4 Albedo = AlbedoTexture.Sample(AlbedoTextureSampler, uv) * Material.Albedo;

    float3 Normal = normalize(Input.Normal);

    // 0.5, 0.5, 1.0 기본 바인딩하면 됨. 그럼 TBN변환 시 정점 노말이 나오고 아니면 정상변환됨.
    Normal = NormalTexture.Sample(NormalTextureSampler, uv).xyz;
    Normal = Normal * 2.0f - 1.0f;
    Normal.y = -Normal.y;
  
    row_major float3x3 TBN;
    float3 BiTangent = Input.Tangent.w * cross(Input.Normal, Input.Tangent.xyz);
    TBN._m00_m01_m02 = Input.Tangent.xyz;
    TBN._m10_m11_m12 = BiTangent;
    TBN._m20_m21_m22 = Input.Normal;

    Normal = normalize(mul(Normal, TBN));
     

    float3 View = normalize(CameraPosition - Input.WorldPos);

    float3 LitColor = float3(0.0f, 0.0f, 0.0f);
    
    LitColor += CalculateCSMShadowFactor(Input.ViewPos, Input.WorldPos) * 
        CalculateRadiance(DirectionalLight.Color * DirectionalLight.Radiance, -DirectionalLight.Direction, Normal, View, Albedo.xyz, Material.Roughness, Material.Metalic);

    for (int i = 0; i < PointLightCount; i++)
    {
        float3 LightDir = g_PointLightList[i].Position - Input.WorldPos;
        float Distance = length(LightDir);
        LightDir /= Distance;

        float3 LightColor = g_PointLightList[i].Color * CalculateExponentFalloff(Distance, g_PointLightList[i].AttenuationRadius, g_PointLightList[i].FalloffExponent);
        LitColor += CalculateRadiance(LightColor, LightDir, Normal, View, Albedo.xyz, Material.Roughness, Material.Metalic);
    }

    //for (int j = 0; j < SpotLightCount; j++)
    //{
    //    LitColor += CalculateShadowFactor(Input.WorldPos, SpotShadowMap, SpotShadowMapSampler) * CalculateSpotLight(g_SpotLightList[j], Input.WorldPos, Normal, viewDir, baseColor, true, specPower);
    //}

    // 원본 알파 보존 (조명은 투명도에 영향 없음)
    float finalAlpha = Albedo.a;

    // 머티리얼 투명도 적용 (0=불투명, 1=투명)
    if (bHasMaterial)
    {
        finalAlpha *= (1.0f - Material.Transparency);
    }

    Output.Color = float4(LitColor, finalAlpha);
    return Output;
}