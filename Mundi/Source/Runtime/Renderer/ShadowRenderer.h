#pragma once
#include "Atlas.h"
#include <d3d11.h>


class D3D11RHI;
struct FVisibleRenderProxySet;
struct FMeshBatchElement;
struct FSpotLightInfo;

class FShadowRenderer
{
public:
	FShadowRenderer() = default;
	~FShadowRenderer() { Release();}

	bool Initialize(D3D11RHI* InDevice);
	void Release();

	void RenderShadowPass(D3D11RHI* InDevice, const FVisibleRenderProxySet* Proxy, TArray<FSpotLightInfo>& SpotLightInfoList, const FVector& DirectionalLightDirection);
	void DrawSpotShadowMap(D3D11RHI* InDevice, TArray<FMeshBatchElement>& Batches, TArray<FSpotLightInfo>& SpotLightInfoList);
	void DrawDirectionalShadowMap(D3D11RHI* InDevice, TArray<FMeshBatchElement>& Batches, const FVector& DirectionalLightDirection);


	ID3D11SamplerState* GetCSMSampler() { return DirectionalShadowSampler; }
	ID3D11ShaderResourceView* GetCSMSRV() { return DirectionalShadowSRV; }
	ID3D11SamplerState* GetSpotShadowSampler() { return SpotShadowSampler; }
	ID3D11ShaderResourceView* GetSpotShadowSRV() { return SpotShadowSRV; }
private:

	bool CreateSpotShadowMap(ID3D11Device* Device);
	bool CreateSpotShadowSRV(ID3D11Device* Device);
	bool CreateSpotShadowDSV(ID3D11Device* Device);
	bool CreateSpotShadowSampler(ID3D11Device* Device);
	bool CreateSpotShadowRasterizer(ID3D11Device* Device);

	bool CreateDirectionalShadowMap(ID3D11Device* Device);
	bool CreateDirectionalShadowSRV(ID3D11Device* Device);
	bool CreateDirectionalShadowDSV(ID3D11Device* Device);
	bool CreateDirectionalShadowSampler(ID3D11Device* Device);
	bool CreateDirectionalShadowRasterizer(ID3D11Device* Device);
	
	bool CreateShadowVS(ID3D11Device* Device);

	void CalculateCSMDepth();

	FAtlas CSMAtlas;

	uint32 SpotShadowWidth = 1024;
	uint32 SpotShadowHeight = 1024;
	// 리소스
	ID3D11Texture2D* SpotShadowMap = nullptr;
	
	// 리소스를 어떻게 사용할지 결정(Depth Stencil 쓰기용)
	ID3D11DepthStencilView* SpotShadowDSV = nullptr;

	// 리소스를 텍스처로 읽는 용도로 쓰겠다
	ID3D11ShaderResourceView* SpotShadowSRV = nullptr;

	// 읽을 때 어떻게 읽을지
	ID3D11SamplerState* SpotShadowSampler = nullptr;

	// 레스터라이저가 알아서 바이어스 정해서 아크네 막아줌
	ID3D11RasterizerState* SpotShadowRasterizerState = nullptr;


	uint32 DirectionalShadowMapSize = 4096;
	uint32 CSMNum = 4;
	float CSMRatio = 3.0f;
	TArray<float> CSMDepth;
	
	ID3D11Texture2D* DirectionalShadowMap = nullptr;
	ID3D11DepthStencilView* DirectionalShadowDSV = nullptr;
	ID3D11ShaderResourceView* DirectionalShadowSRV = nullptr;
	ID3D11SamplerState* DirectionalShadowSampler = nullptr;
	ID3D11RasterizerState* DirectionalShadowRasterizerState = nullptr;

	//PS는 필요 없음, 레이터라이즈만 하면 깊이값이 나옴.
	ID3D11VertexShader* ShadowVS = nullptr;
	
	ID3D11InputLayout* ShadowInputLayout = nullptr;

};