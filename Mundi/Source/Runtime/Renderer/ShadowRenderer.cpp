#include "pch.h"
#include "ShadowRenderer.h"
#include "d3d11.h"
#include "SceneRenderer.h"
#include "MeshComponent.h"
#include "MeshBatchElement.h"

bool FShadowRenderer::Initialize(D3D11RHI* InDevice)
{
	ID3D11Device* Device = InDevice->GetDevice();

	if (!Device)
	{
		return false;
	}
	
	D3D11_TEXTURE2D_DESC ShadowTextureDesc{};
	ShadowTextureDesc.Width = Width;
	ShadowTextureDesc.Height = Height;
	// SRV, DSV 둘다 사용해야하므로 TYPELESS
	ShadowTextureDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	ShadowTextureDesc.ArraySize = 1;
	ShadowTextureDesc.MipLevels = 1;
	ShadowTextureDesc.SampleDesc.Count = 1;
	ShadowTextureDesc.SampleDesc.Quality = 0;
	ShadowTextureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	ShadowTextureDesc.CPUAccessFlags = 0;
	ShadowTextureDesc.Usage = D3D11_USAGE_DEFAULT;

	if (FAILED(Device->CreateTexture2D(&ShadowTextureDesc, nullptr, &ShadowTexture)))
	{
		return false;
	}

	D3D11_DEPTH_STENCIL_VIEW_DESC ShadowDSVDesc{};
	ShadowDSVDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	ShadowDSVDesc.Format = DXGI_FORMAT_D32_FLOAT;
	ShadowDSVDesc.Texture2D.MipSlice = 0;

	if (FAILED(Device->CreateDepthStencilView(ShadowTexture, &ShadowDSVDesc, &ShadowDSV)))
	{
		return false;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC ShadowSRVDesc{};
	ShadowSRVDesc.Format = DXGI_FORMAT_R32_FLOAT;
	ShadowSRVDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	ShadowSRVDesc.Texture2D.MipLevels = 1;
	ShadowSRVDesc.Texture2D.MostDetailedMip = 0;

	if (FAILED(Device->CreateShaderResourceView(ShadowTexture, &ShadowSRVDesc, &ShadowSRV)))
	{
		
		return false;
	}

	D3D11_SAMPLER_DESC ShadowSamplerDesc{};
	ShadowSamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.BorderColor[0] = 1.0f;
	ShadowSamplerDesc.BorderColor[1] = 1.0f;
	ShadowSamplerDesc.BorderColor[2] = 1.0f;
	ShadowSamplerDesc.BorderColor[3] = 1.0f;
	ShadowSamplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	// 내가 지정한 값이랑 텍셀 값이랑 비교해서 작거나 같으면 참 
	ShadowSamplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	// 밉맵 쓰는 경우 카메라 거리에 따라 접근할 수 있는 밉맵 최소, 최대 레벨
	ShadowSamplerDesc.MinLOD = .0f;
	ShadowSamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	if (FAILED(Device->CreateSamplerState(&ShadowSamplerDesc, &ShadowSampler)))
	{
		return false;
	}

	D3D11_RASTERIZER_DESC ShadowRasterizerDesc{};
	ShadowRasterizerDesc.CullMode = D3D11_CULL_BACK;
	ShadowRasterizerDesc.DepthBias = 1000;
	ShadowRasterizerDesc.DepthBiasClamp = 0.0f;
	ShadowRasterizerDesc.SlopeScaledDepthBias = 1.5f;
	ShadowRasterizerDesc.FillMode = D3D11_FILL_SOLID;
	ShadowRasterizerDesc.FrontCounterClockwise = false;
	ShadowRasterizerDesc.DepthClipEnable = TRUE;

	if (FAILED(Device->CreateRasterizerState(&ShadowRasterizerDesc, &ShadowRasterizerState)))
	{
		return false;
	}

	ID3DBlob* VSBlob;
	ID3DBlob* ErrorBlob;

	HRESULT Result = D3DCompileFromFile(
		L"Shaders/Pass/ShadowDepth_VS.hlsl",
		nullptr,
		D3D_COMPILE_STANDARD_FILE_INCLUDE,
		"mainVS",
		"vs_5_0",
		0,
		0,
		&VSBlob,
		&ErrorBlob
	);
	
	if (FAILED(Result))
	{
		if (ErrorBlob)
		{
			OutputDebugStringA((const char*)ErrorBlob->GetBufferPointer());
			std::cerr << "[ShadowDepthVS] " << (const char*)ErrorBlob->GetBufferPointer() << std::endl;
		}
		return false;
	}

	Result = InDevice->GetDevice()->CreateVertexShader(
		VSBlob->GetBufferPointer(),
		VSBlob->GetBufferSize(),
		nullptr,
		&ShadowVS
	);

	if (FAILED(Result))
	{
		return false;
	}

	D3D11_INPUT_ELEMENT_DESC ShadowInputLayoutDesc[] =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA,0}
	};

	Result = InDevice->GetDevice()->CreateInputLayout(
		ShadowInputLayoutDesc,
		ARRAYSIZE(ShadowInputLayoutDesc),
		VSBlob->GetBufferPointer(),
		VSBlob->GetBufferSize(),
		&ShadowInputLayout
	);

	if (FAILED(Result))
	{
		return false;
	}

	VSBlob->Release();

	return true;
}

void FShadowRenderer::Release()
{
	if (ShadowTexture)
	{
		ShadowTexture->Release();
		ShadowTexture = nullptr;
	}
	if (ShadowDSV)
	{
		ShadowDSV->Release();
		ShadowDSV = nullptr;
	}
	if (ShadowSRV)
	{
		ShadowSRV->Release();
		ShadowSRV = nullptr;
	}
	if (ShadowRasterizerState)
	{
		ShadowRasterizerState->Release();
		ShadowRasterizerState = nullptr;
	}
	if (ShadowSampler)
	{
		ShadowSampler->Release();
		ShadowSampler = nullptr;
	}
	if (ShadowVS)
	{
		ShadowVS->Release();
		ShadowVS = nullptr;
	}
	if (ShadowInputLayout)
	{
		ShadowInputLayout->Release();
		ShadowInputLayout = nullptr;
	}
}

void FShadowRenderer::RenderShadowPass(D3D11RHI* InDevice, const FVisibleRenderProxySet* Proxy, TArray<FSpotLightInfo>& SpotLightInfoList)
{
	TArray<FMeshBatchElement> MeshBatchElements;
	for (UMeshComponent* MeshComponent : Proxy->Meshes)
	{
		MeshComponent->CollectShadowBatch(MeshBatchElements);
	}

	DrawShadowMap(InDevice, MeshBatchElements, SpotLightInfoList);
}

void FShadowRenderer::DrawShadowMap(D3D11RHI* InDevice, TArray<FMeshBatchElement>& Batches, TArray<FSpotLightInfo>& SpotLightInfoList)
{
	ID3D11DeviceContext* DeviceContext = InDevice->GetDeviceContext();

	if (Batches.Num() > 0 && SpotLightInfoList.Num() > 0)
	{
		DeviceContext->IASetInputLayout(ShadowInputLayout);

		const FSpotLightInfo& SpotLight = SpotLightInfoList.front();
		FMatrix V = FMatrix::LookAtLH(SpotLight.Position, SpotLight.Position + SpotLight.Direction, FVector(0, 0, 1));

		FMatrix P = FMatrix::PerspectiveFovLH(DegreesToRadians(SpotLight.OuterConeAngle*2), 1.0f, 1.0f, SpotLight.AttenuationRadius);
		
		ID3D11ShaderResourceView* View{ nullptr };
		DeviceContext->PSSetShaderResources(5, 1, &View);
		DeviceContext->ClearDepthStencilView(ShadowDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);
		DeviceContext->OMSetRenderTargets(0, nullptr, ShadowDSV);

		D3D11_VIEWPORT Viewport{};

		Viewport.TopLeftY = 0.0f;
		Viewport.TopLeftX = 0.0f;
		Viewport.Width = Width;
		Viewport.Height = Height;
		Viewport.MaxDepth = 1.0f;
		Viewport.MinDepth = 0.0f;

		DeviceContext->RSSetViewports(1, &Viewport);

		DeviceContext->RSSetState(ShadowRasterizerState);

		DeviceContext->PSSetShader(nullptr, nullptr, 0);

		DeviceContext->VSSetShader(ShadowVS, nullptr, 0);


		for (const FMeshBatchElement& Batch : Batches)
		{
			UINT Offset = 0;
			DeviceContext->IASetPrimitiveTopology(Batch.PrimitiveTopology);
			DeviceContext->IASetVertexBuffers(0, 1, &Batch.VertexBuffer, &Batch.VertexStride, &Offset);
			DeviceContext->IASetIndexBuffer(Batch.IndexBuffer, DXGI_FORMAT_R32_UINT, 0);

			InDevice->SetAndUpdateConstantBuffer(ModelBufferType(Batch.WorldMatrix));
			InDevice->SetAndUpdateConstantBuffer(ShadowLightVPType(V*P));

			DeviceContext->DrawIndexed(Batch.IndexCount, Batch.StartIndex, Batch.BaseVertexIndex);
		}
	}
}
