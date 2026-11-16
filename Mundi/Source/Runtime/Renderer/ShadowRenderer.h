#pragma once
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

	void RenderShadowPass(D3D11RHI* InDevice, const FVisibleRenderProxySet* Proxy, TArray<FSpotLightInfo>& SpotLightInfoList);
	void DrawShadowMap(D3D11RHI* InDevice, TArray<FMeshBatchElement>& Batches, TArray<FSpotLightInfo>& SpotLightInfoList);

	ID3D11SamplerState* GetShadowSampler() { return ShadowSampler; }
	ID3D11ShaderResourceView* GetShadowSRV() { return ShadowSRV; }
private:
	uint32 Width = 1024;
	uint32 Height = 1024;

	// 리소스
	ID3D11Texture2D* ShadowTexture = nullptr;
	
	// 리소스를 어떻게 사용할지 결정(Depth Stencil 쓰기용)
	ID3D11DepthStencilView* ShadowDSV = nullptr;

	// 리소스를 텍스처로 읽는 용도로 쓰겠다
	ID3D11ShaderResourceView* ShadowSRV = nullptr;

	// 읽을 때 어떻게 읽을지
	ID3D11SamplerState* ShadowSampler = nullptr;

	// 레스터라이저가 알아서 바이어스 정해서 아크네 막아줌
	ID3D11RasterizerState* ShadowRasterizerState = nullptr;

	//PS는 필요 없음, 레이터라이즈만 하면 깊이값이 나옴.
	ID3D11VertexShader* ShadowVS = nullptr;
	
	ID3D11InputLayout* ShadowInputLayout = nullptr;

};