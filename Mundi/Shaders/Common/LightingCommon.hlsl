//================================================================================================
// Filename:      LightingCommon.hlsl
// Description:   조명 계산 공통 함수
//                매크로를 통해 GOURAUD, LAMBERT, PHONG 조명 모델 지원
//================================================================================================

// 주의: 이 파일은 다음 파일들 이후에 include 되어야 함:
// - LightStructures.hlsl
// - LightingBuffers.hlsl

//================================================================================================
// Specular 계산 방식 선택
//================================================================================================
// USE_BLINN_PHONG 정의됨: Half-vector 기반 Blinn-Phong (더 빠르고 부드러운 하이라이트)
// USE_BLINN_PHONG 주석 처리: Reflection vector 기반 전통적인 Phong (더 날카로운 하이라이트)
#define USE_BLINN_PHONG 1
#define PI	3.1415926535897932384626433832795

//================================================================================================
// 유틸리티 함수
//================================================================================================

//// 타일 인덱스 계산 (픽셀 위치로부터)
//// SV_POSITION은 픽셀 중심 좌표 (0.5, 0.5 offset)
//uint CalculateTileIndex(float4 screenPos)
//{
//    uint tileX = uint(screenPos.x) / TileSize;
//    uint tileY = uint(screenPos.y) / TileSize;
//    return tileY * TileCountX + tileX;
//}
//
//// 타일별 라이트 인덱스 데이터의 시작 오프셋 계산
//uint GetTileDataOffset(uint tileIndex)
//{
//    // MaxLightsPerTile = 256 (TileLightCuller.h와 일치)
//    const uint MaxLightsPerTile = 256;
//    return tileIndex * MaxLightsPerTile;
//}

//================================================================================================
// 기본 조명 계산 함수
//================================================================================================

// Ambient Light 계산 (OBJ/MTL 표준)
// 공식: Ambient = La × Ka
// 주의: light.Color (La)는 이미 Intensity와 Temperature가 포함됨
// ambientColor: 재질의 Ambient Color (Ka) - Diffuse Color가 아님!
//float3 CalculateAmbientLight(FAmbientLightInfo light, float3 ambientColor)
//{
//    // OBJ/MTL 표준: La × Ka
//    return light.Color.rgb * ambientColor;
//}
//
//// Diffuse Light 계산 (Lambert)
//// 제공된 materialColor 사용 (텍스처가 있으면 포함됨)
//// 주의: lightColor는 이미 Intensity가 포함됨 (C++에서 계산)
//float3 CalculateDiffuse(float3 lightDir, float3 normal, float4 lightColor, float4 materialColor)
//{
//    float NdotL = max(dot(normal, lightDir), 0.0f);
//    // materialColor를 직접 사용 (이미 텍스처가 포함되어 있으면 포함됨)
//    return lightColor.rgb * materialColor.rgb * NdotL;
//}

// Specular 색상 결정 매크로
// 각 셰이더에서 include 전에 이 매크로를 정의하여 커스터마이즈 가능
// 기본값: 흰색 스페큘러 (1,1,1)
#ifndef SPECULAR_COLOR
    #define SPECULAR_COLOR float3(1.0f, 1.0f, 1.0f)
#endif

//// Specular Light 계산 함수
//// USE_BLINN_PHONG 매크로에 따라 Blinn-Phong 또는 전통적인 Phong 방식 사용
//// 주의: lightColor는 이미 Intensity가 포함됨 (C++에서 계산)
//// 주의: SPECULAR_COLOR 매크로로 specular 색상 제어 (기본: 흰색)
//float3 CalculateSpecular(float3 lightDir, float3 normal, float3 viewDir, float4 lightColor, float specularPower)
//{
//    float3 specularColor = SPECULAR_COLOR;
//
//#ifdef USE_BLINN_PHONG
//    // Blinn-Phong 방식: Half-vector 기반 (더 빠르고 부드러운 하이라이트)
//    float3 halfVec = normalize(lightDir + viewDir);
//    float NdotH = max(dot(normal, halfVec), 0.0f);
//    float specular = pow(NdotH, specularPower);
//    return lightColor.rgb * specularColor * specular;
//#else
//    // 전통적인 Phong 방식: Reflection vector 기반 (더 날카로운 하이라이트)
//    float3 reflectDir = reflect(-lightDir, normal);
//    float RdotV = max(dot(reflectDir, viewDir), 0.0f);
//    float specular = pow(RdotV, 0.1f);
//    return lightColor.rgb * specularColor * specular;
//#endif
//}



//================================================================================================
// 통합 조명 계산 함수
//================================================================================================

// Directional Light 계산 (Diffuse + Specular)
//float3 CalculateDirectionalLight(FDirectionalLightInfo light, float3 normal, float3 viewDir, float4 materialColor, bool includeSpecular, float specularPower)
//{
//    // Light.Direction이 영벡터인 경우, 정규화 문제 방지
//    if (all(light.Direction == float3(0.0f, 0.0f, 0.0f)))
//    {
//        return float3(0.0f, 0.0f, 0.0f);
//    }
//
//    float3 lightDir = normalize(-light.Direction);
//
//    // Diffuse (light.Color는 이미 Intensity 포함)
//    float3 diffuse = CalculateDiffuse(lightDir, normal, light.Color, materialColor);
//
//    // Specular (선택사항)
//    float3 specular = float3(0.0f, 0.0f, 0.0f);
//    if (includeSpecular)
//    {
//        specular = CalculateSpecular(lightDir, normal, viewDir, light.Color, specularPower);
//    }
//
//    return diffuse + specular;
//}
//
//// Point Light 계산 (Diffuse + Specular with Attenuation and Falloff)
//float3 CalculatePointLight(FPointLightInfo light, float3 worldPos, float3 normal, float3 viewDir, float4 materialColor, bool includeSpecular, float specularPower)
//{
//    float3 lightVec = light.Position - worldPos;
//    float distance = length(lightVec);
//
//    // epsilon으로 0으로 나누기 방지
//    distance = max(distance, 0.0001f);
//    float3 lightDir = lightVec / distance;
//
//    // Falloff 모드에 따라 감쇠 계산
//    float attenuation;
//    if (light.bUseInverseSquareFalloff)
//    {
//        // 물리 기반 역제곱 감쇠 (Unreal Engine 스타일)
//        attenuation = CalculateInverseSquareFalloff(distance, light.AttenuationRadius);
//    }
//    else
//    {
//        // 더 큰 제어를 위한 예술적 지수 기반 감쇠
//        attenuation = CalculateExponentFalloff(distance, light.AttenuationRadius, light.FalloffExponent);
//    }
//
//    // Diffuse (light.Color는 이미 Intensity 포함)
//    float3 diffuse = CalculateDiffuse(lightDir, normal, light.Color, materialColor) * attenuation;
//
//    // Specular (선택사항)
//    float3 specular = float3(0.0f, 0.0f, 0.0f);
//    if (includeSpecular)
//    {
//        specular = CalculateSpecular(lightDir, normal, viewDir, light.Color, specularPower) * attenuation;
//    }
//
//    return diffuse + specular;
//}
//
//// Spot Light 계산 (Diffuse + Specular with Attenuation and Cone)
//float3 CalculateSpotLight(FSpotLightInfo light, float3 worldPos, float3 normal, float3 viewDir, float4 materialColor, bool includeSpecular, float specularPower)
//{
//    float3 lightVec = light.Position - worldPos;
//    float distance = length(lightVec);
//
//    // epsilon으로 0으로 나누기 방지
//    distance = max(distance, 0.0001f);
//    float3 lightDir = lightVec / distance;
//    float3 spotDir = normalize(light.Direction);
//
//    // Spot 원뿔 감쇠 (각도 공간에서 보간하여 중간에서 급격하게 변함)
//    float cosAngle = dot(-lightDir, spotDir);
//
//    // cosine 공간 대신 각도 공간에서 보간 (균등한 감쇠를 위해)
//    float angle = degrees(acos(saturate(cosAngle)));  // 현재 각도 (도 단위)
//
//    // inner cone에서 1, outer cone에서 0, 중간에서 급격하게 변함
//    float spotAttenuation = 1.0 - smoothstep(light.InnerConeAngle, light.OuterConeAngle, angle);
//
//    // Falloff 모드에 따라 거리 감쇠 계산
//    float distanceAttenuation;
//    if (light.bUseInverseSquareFalloff)
//    {
//        // 물리 기반 역제곱 감쇠 (Unreal Engine 스타일)
//        distanceAttenuation = CalculateInverseSquareFalloff(distance, light.AttenuationRadius);
//    }
//    else
//    {
//        // 더 큰 제어를 위한 예술적 지수 기반 감쇠
//        distanceAttenuation = CalculateExponentFalloff(distance, light.AttenuationRadius, light.FalloffExponent);
//    }
//
//    // 두 감쇠를 결합
//    float attenuation = distanceAttenuation * spotAttenuation;
//
//    // Diffuse (light.Color는 이미 Intensity 포함)
//    float3 diffuse = CalculateDiffuse(lightDir, normal, light.Color, materialColor) * attenuation;
//
//    // Specular (선택사항)
//    float3 specular = float3(0.0f, 0.0f, 0.0f);
//    if (includeSpecular)
//    {
//        specular = CalculateSpecular(lightDir, normal, viewDir, light.Color, specularPower) * attenuation;
//    }
//
//    return diffuse + specular;
//}

// Unreal Engine: Inverse Square Falloff (물리 기반)
// https://docs.unrealengine.com/en-US/BuildingWorlds/LightingAndShadows/PhysicalLightUnits/
float CalculateInverseSquareFalloff(float distance, float attenuationRadius)
{
    // Unreal Engine의 역제곱 감쇠 with 부드러운 윈도우 함수
    float distanceSq = distance * distance;
    float radiusSq = attenuationRadius * attenuationRadius;

    // 기본 역제곱 법칙: I = 1 / (distance^2)
    float basicFalloff = 1.0f / max(distanceSq, 0.01f * 0.01f); // 0으로 나누기 방지

    // attenuationRadius에서 0에 도달하는 부드러운 윈도우 함수 적용
    // 반경 경계에서 급격한 차단을 방지
    float distanceRatio = saturate(distance / attenuationRadius);
    float windowAttenuation = pow(1.0f - pow(distanceRatio, 4.0f), 2.0f);

    return basicFalloff * windowAttenuation;
}

// Unreal Engine: Light Falloff Exponent (예술적 제어)
// 물리적으로 정확하지 않지만 예술적 제어 제공
float CalculateExponentFalloff(float distance, float attenuationRadius, float falloffExponent)
{
    // 정규화된 거리 (라이트 중심에서 0, 반경 경계에서 1)
    float distanceRatio = saturate(distance / attenuationRadius);

    // 단순 지수 기반 감쇠: attenuation = (1 - ratio)^exponent
    // falloffExponent가 곡선을 제어:
    // - exponent = 1: 선형 감쇠
    // - exponent > 1: 더 빠른 감쇠 (더 날카로움)
    // - exponent < 1: 더 느린 감쇠 (더 부드러움)
    float attenuation = pow(1.0f - pow(distanceRatio, 2.0f), max(falloffExponent, 0.1f));

    return attenuation;
}


float3 CalculateFresnel(float3 LightDir, float3 Halfway, float3 Albedo, float Metalic)
{
    // 원래 파장에 따라 굴절률이 다름. 같은 표면 굴절률은 다 똑같으니까 텍스처 저장기하기보단 그냥 컬러로 들고있는 게 나음
    // pow((1 - IOR) / (1 + IOR), 2)에서 유전체는 파장에 따른 굴절률 차이가 거의 없고 
    // 물체마다 차이가 거의 없고 결과적으로 반사율 차이도 거의 없어서 IOR을 1.5로(F0 = 0.04) 통일함.
    // 금속은 파장마다 굴절률이 극단적으로 달라지고 금속은 diffuse가 0이니까 물체 색상 자체가
    // 굴절률에 따라 달라지므로 그냥 Albedo에 굴절률 저장함. 금속 아니면 유전체라 보통은 메탈릭은 1 아니면 0임.

    float U = dot(LightDir, Halfway);

    float3 F0 = lerp(float3(0.04, 0.04, 0.04), Albedo, Metalic);
    float3 ReflectionRatio = F0 + (1 - F0) * pow((1 - U), 5);

    return ReflectionRatio;
}

float CalculateGeometry(float3 View, float3 Normal, float Roughness)
{
    float C = dot(View, Normal);

    float Geometry = (2 * C) / (C + sqrt(Roughness * Roughness + (1 - Roughness * Roughness) * C * C));

    return Geometry;
}

float CalculateNDF(float3 Halfway, float3 Normal, float Roughness)
{
    float C = dot(Normal, Halfway);

    return Roughness * Roughness / (PI * (pow((Roughness * Roughness - 1) * C * C + 1, 2)));
}

// 타원 z축 높이비 -> Roughness, diffuse 상수 c -> Albedo, IOR -> Metalic, Albedo
float3 CalculateRadiance(float3 LightColor, float3 LightDir, float3 Normal, float3 View, float3 Albedo, float Roughness, float Metalic)
{
    float C = dot(LightDir, Normal);
    if (C < 0)
        return float3(0, 0, 0);
    float3 Halfway = (LightDir + View) / length(LightDir + View);

    // 왜 float3?? -> 파장별 radiance 계산
    float3 F = CalculateFresnel(LightDir, Halfway, Albedo, Metalic);

    
    float D = CalculateNDF(Halfway, Normal, Roughness*Roughness);

    float G = CalculateGeometry(View, Normal, Roughness * Roughness);

    // 금속에서 diffuse항 없애려고 메탈릭을 곱함
    float3 BRDF = D * F * G / (4 * dot(View, Normal) * C) + (1-F) * (1-Metalic) * Albedo/PI;

    float3 Radiance = LightColor * C * BRDF;

    return Radiance;
}