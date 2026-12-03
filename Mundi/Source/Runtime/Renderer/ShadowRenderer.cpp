#include "pch.h"
#include "ShadowRenderer.h"
#include "d3d11.h"
#include "SceneRenderer.h"
#include "MeshComponent.h"
#include "MeshBatchElement.h"
#include "CameraActor.h"
#include "CameraComponent.h"
#include "Geometry.h"

bool FShadowRenderer::Initialize(D3D11RHI* InDevice)
{
	ID3D11Device* Device = InDevice->GetDevice();

	if (!Device)
	{
		return false;
	}
	
	if (!CreateSpotShadowMap(Device)) { return false; }
	if (!CreateSpotShadowSRV(Device)) { return false; }
	if (!CreateSpotShadowDSV(Device)) { return false; }
	if (!CreateSpotShadowSampler(Device)) { return false; }
	if (!CreateSpotShadowRasterizer(Device)) { return false; }

	if (!CreateDirectionalShadowMap(Device)) { return false; }
	if (!CreateDirectionalShadowSRV(Device)) { return false; }
	if (!CreateDirectionalShadowDSV(Device)) { return false; }
	if (!CreateDirectionalShadowSampler(Device)) { return false; }
	if (!CreateDirectionalShadowRasterizer(Device)) { return false; }

	if (!CreateShadowVS(Device)) { return false; }
	



	return true;
}

void FShadowRenderer::Release()
{
	if (SpotShadowMap) { SpotShadowMap->Release();	SpotShadowMap = nullptr; }
	if (SpotShadowDSV) { SpotShadowDSV->Release();	SpotShadowDSV = nullptr; }
	if (SpotShadowSRV) { SpotShadowSRV->Release();	SpotShadowSRV = nullptr;}
	if (SpotShadowSampler) { SpotShadowSampler->Release();	SpotShadowSampler = nullptr; }
	if (SpotShadowRasterizerState) { SpotShadowRasterizerState->Release();	SpotShadowRasterizerState = nullptr; }

	if (DirectionalShadowMap) { DirectionalShadowMap->Release();	DirectionalShadowMap = nullptr; }
	if (DirectionalShadowSRV) { DirectionalShadowSRV->Release();	DirectionalShadowSRV = nullptr; }
	if (DirectionalShadowDSV) { DirectionalShadowDSV->Release();	DirectionalShadowDSV = nullptr; }
	if (DirectionalShadowSampler) { DirectionalShadowSampler->Release();	DirectionalShadowSampler = nullptr; }
	if (DirectionalShadowRasterizerState) { DirectionalShadowRasterizerState->Release();	DirectionalShadowRasterizerState = nullptr; }

	if (ShadowVS) { ShadowVS->Release();	ShadowVS = nullptr; }
	if (ShadowInputLayout) { ShadowInputLayout->Release();	ShadowInputLayout = nullptr; }
}

void FShadowRenderer::RenderShadowPass(D3D11RHI* InDevice, const FVisibleRenderProxySet* Proxy, TArray<FSpotLightInfo>& SpotLightInfoList, const FVector& DirectionalLightDirection)
{

	if (SpotLightInfoList.Num() > 0 || !DirectionalLightDirection.IsZero())
	{
		TArray<FMeshBatchElement> MeshBatchElements;
		for (UMeshComponent* MeshComponent : Proxy->Meshes)
		{
			MeshComponent->CollectShadowBatch(MeshBatchElements);
		}

		if (MeshBatchElements.Num() > 0)
		{
			ID3D11DeviceContext* DeviceContext = InDevice->GetDeviceContext();
			if (!DeviceContext)
			{
				return;
			}


			DeviceContext->PSSetShader(nullptr, nullptr, 0);

			DeviceContext->VSSetShader(ShadowVS, nullptr, 0);
			DeviceContext->IASetInputLayout(ShadowInputLayout);

			ID3D11ShaderResourceView* View[2]{ nullptr , nullptr};
			DeviceContext->PSSetShaderResources(5, 2, View);
			//InDevice->OMSetDepthStencilState(EComparisonFunc::GreaterEqual);
			DrawSpotShadowMap(InDevice, MeshBatchElements, SpotLightInfoList);
			DrawDirectionalShadowMap(InDevice, MeshBatchElements, DirectionalLightDirection);

		}
	}
}

void FShadowRenderer::DrawDirectionalShadowMap(D3D11RHI* InDevice, TArray<FMeshBatchElement>& Batches, const FVector& DirectionalLightDirection)
{

	ID3D11DeviceContext* DeviceContext = InDevice->GetDeviceContext();

	if (!DirectionalLightDirection.IsZero())
	{
		FMatrix V = FMatrix::LookAtLH(FVector::Zero(), DirectionalLightDirection, FVector(0, 0, 1));
		
		TArray<FVector> ViewFrustumPoints;

		// Not Include CameraPosition
		UCameraComponent* Cam = GWorld->GetCameraActor()->GetCameraComponent();
		Cam-> GetViewFrustumPoints(ViewFrustumPoints);

		CalculateCSMDepth();

		float Far = Cam->GetFarClip();
		float Near = Cam->GetNearClip();

		InDevice->OMSetDepthStencilState(EComparisonFunc::LessEqual);
		DeviceContext->RSSetState(DirectionalShadowRasterizerState);
		DeviceContext->ClearDepthStencilView(DirectionalShadowDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);
		DeviceContext->OMSetRenderTargets(0, nullptr, DirectionalShadowDSV);

		CSMType CSMConstantType;
		CSMConstantType.CSMNum = CSMNum;
		CSMConstantType.CSMDepthList[0] = FVector4(CSMDepth[1], CSMDepth[2], CSMDepth[3], CSMDepth[4]);

		for (int Index = 0; Index < CSMNum; Index++)
		{
			TArray<FVector> NearPoints;
			TArray<FVector> FarPoints;

			NearPoints.SetNum(4);
			FarPoints.SetNum(4);

			NearPoints[0] = ViewFrustumPoints[0] * CSMDepth[Index] / Near;
			NearPoints[1] = ViewFrustumPoints[1] * CSMDepth[Index] / Near;
			NearPoints[2] = ViewFrustumPoints[2] * CSMDepth[Index] / Near;
			NearPoints[3] = ViewFrustumPoints[3] * CSMDepth[Index] / Near;
			
			FarPoints[0] = ViewFrustumPoints[4] * CSMDepth[Index+1] / Far;
			FarPoints[1] = ViewFrustumPoints[5] * CSMDepth[Index+1] / Far;
			FarPoints[2] = ViewFrustumPoints[6] * CSMDepth[Index+1] / Far;
			FarPoints[3] = ViewFrustumPoints[7] * CSMDepth[Index+1] / Far;

			FSphere Sphere = FGeometry::CalculateSphereCenterRadius(NearPoints, FarPoints);

			Sphere.Center = (Sphere.Center + Cam->GetWorldLocation()) * V;

			float TexelSizeInWorld = (Sphere.Radius * 2) / DirectionalShadowMapSize;

			Sphere.Center.X = std::floor(Sphere.Center.X / TexelSizeInWorld) * TexelSizeInWorld;
			Sphere.Center.Y = std::floor(Sphere.Center.Y / TexelSizeInWorld) * TexelSizeInWorld;

			FMatrix P = FMatrix::OrthoLHOffCenter(Sphere.Center.X - Sphere.Radius, Sphere.Center.X + Sphere.Radius,
				Sphere.Center.Y - Sphere.Radius, Sphere.Center.Y + Sphere.Radius,
				Sphere.Center.Z - Sphere.Radius, Sphere.Center.Z + Sphere.Radius);

			FMatrix VPMatrix = V * P;
			CSMConstantType.VPMatrix[Index] = VPMatrix;

			D3D11_VIEWPORT Viewport{};

			FViewportInfo CSMViewport = CSMAtlas.GetCSMAtlasViewportInfo(Index);
			Viewport.TopLeftY = CSMViewport.OffsetY;
			Viewport.TopLeftX = CSMViewport.OffsetX;
			Viewport.Width = CSMViewport.SizeX;
			Viewport.Height = CSMViewport.SizeY;
			Viewport.MaxDepth = 1.0f;
			Viewport.MinDepth = 0.0f;
			CSMConstantType.AtlasInfos[Index].OffsetX = (float)CSMViewport.OffsetX / (DirectionalShadowMapSize*2);
			CSMConstantType.AtlasInfos[Index].OffsetY = (float)CSMViewport.OffsetY / (DirectionalShadowMapSize * 2);
			CSMConstantType.AtlasInfos[Index].SizeX = (float)CSMViewport.SizeX / (DirectionalShadowMapSize * 2);
			CSMConstantType.AtlasInfos[Index].SizeY = (float)CSMViewport.SizeY / (DirectionalShadowMapSize * 2);

			DeviceContext->RSSetViewports(1, &Viewport);


			for (const FMeshBatchElement& Batch : Batches)
			{
				UINT Offset = 0;
				DeviceContext->IASetPrimitiveTopology(Batch.PrimitiveTopology);
				DeviceContext->IASetVertexBuffers(0, 1, &Batch.VertexBuffer, &Batch.VertexStride, &Offset);
				DeviceContext->IASetIndexBuffer(Batch.IndexBuffer, DXGI_FORMAT_R32_UINT, 0);

				InDevice->SetAndUpdateConstantBuffer(ModelBufferType(Batch.WorldMatrix));
				InDevice->SetAndUpdateConstantBuffer(ShadowLightVPType(VPMatrix));

				DeviceContext->DrawIndexed(Batch.IndexCount, Batch.StartIndex, Batch.BaseVertexIndex);
			}
		}
		InDevice->SetAndUpdateConstantBuffer(CSMConstantType);
	}
}

void FShadowRenderer::DrawSpotShadowMap(D3D11RHI* InDevice, TArray<FMeshBatchElement>& Batches, TArray<FSpotLightInfo>& SpotLightInfoList)
{
	ID3D11DeviceContext* DeviceContext = InDevice->GetDeviceContext();

	if (SpotLightInfoList.Num()>0)
	{

		const FSpotLightInfo& SpotLight = SpotLightInfoList.front();
		FMatrix V = FMatrix::LookAtLH(SpotLight.Position, SpotLight.Position + SpotLight.Direction, FVector(0, 0, 1));

		FMatrix P = FMatrix::PerspectiveFovLH(DegreesToRadians(SpotLight.OuterConeAngle*2), 1.0f, SpotLight.AttenuationRadius, 1.0f);

		D3D11_VIEWPORT Viewport{};

		Viewport.TopLeftY = 0.0f;
		Viewport.TopLeftX = 0.0f;
		Viewport.Width = SpotShadowWidth;
		Viewport.Height = SpotShadowHeight;
		Viewport.MaxDepth = 1.0f;
		Viewport.MinDepth = 0.0f;

		DeviceContext->RSSetViewports(1, &Viewport);

		InDevice->OMSetDepthStencilState(EComparisonFunc::GreaterEqual);
		DeviceContext->RSSetState(SpotShadowRasterizerState);

		DeviceContext->ClearDepthStencilView(SpotShadowDSV, D3D11_CLEAR_DEPTH, 0.0f, 0);
		DeviceContext->OMSetRenderTargets(0, nullptr, SpotShadowDSV);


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

void FShadowRenderer::CalculateCSMDepth()
{

	// sum(a, ar, .... ar^{N-1}) -> a(r^N - 1) / (r - 1) = f-n -> a = (f-n)(r-1)/(r^N-1)
	// n + a(r^i - 1) / (r - 1) = zi -> zi = n + (f-n)(r^i-1)/(r^N-1)

	UCameraComponent* Cam = GWorld->GetCameraActor()->GetCameraComponent();
	if (Cam)
	{
		float Near = Cam->GetNearClip();
		float Far = Cam->GetFarClip();

		CSMDepth.SetNum(CSMNum+1);

		for (int Index = 0; Index <= CSMNum; Index++)
		{
			CSMDepth[Index] = Near + (Far - Near) * (std::pow(CSMRatio, Index) - 1) / (std::pow(CSMRatio, CSMNum) - 1);
		}
	}
}

///////////////////////////////////////////보일러플레이트//////////////////////////////////////////


bool FShadowRenderer::CreateSpotShadowMap(ID3D11Device* Device)
{
	D3D11_TEXTURE2D_DESC ShadowMapDesc{};
	ShadowMapDesc.Width = SpotShadowWidth;
	ShadowMapDesc.Height = SpotShadowHeight;
	// SRV, DSV 둘다 사용해야하므로 TYPELESS
	ShadowMapDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	ShadowMapDesc.ArraySize = 1;
	ShadowMapDesc.MipLevels = 1;
	ShadowMapDesc.SampleDesc.Count = 1;
	ShadowMapDesc.SampleDesc.Quality = 0;
	ShadowMapDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	ShadowMapDesc.CPUAccessFlags = 0;
	ShadowMapDesc.Usage = D3D11_USAGE_DEFAULT;

	if (FAILED(Device->CreateTexture2D(&ShadowMapDesc, nullptr, &SpotShadowMap)))
	{
		return false;
	}

	return true;
}

bool FShadowRenderer::CreateSpotShadowSRV(ID3D11Device* Device)
{
	D3D11_DEPTH_STENCIL_VIEW_DESC ShadowDSVDesc{};
	ShadowDSVDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	ShadowDSVDesc.Format = DXGI_FORMAT_D32_FLOAT;
	ShadowDSVDesc.Texture2D.MipSlice = 0;

	if (FAILED(Device->CreateDepthStencilView(SpotShadowMap, &ShadowDSVDesc, &SpotShadowDSV)))
	{
		return false;
	}
	return true;
}

bool FShadowRenderer::CreateSpotShadowDSV(ID3D11Device* Device)
{
	 D3D11_SHADER_RESOURCE_VIEW_DESC ShadowSRVDesc{};
	 ShadowSRVDesc.Format = DXGI_FORMAT_R32_FLOAT;
	 ShadowSRVDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	 ShadowSRVDesc.Texture2D.MipLevels = 1;
	 ShadowSRVDesc.Texture2D.MostDetailedMip = 0;

	 if (FAILED(Device->CreateShaderResourceView(SpotShadowMap, &ShadowSRVDesc, &SpotShadowSRV)))
	 {

		 return false;
	 }
	 return true;
}

bool FShadowRenderer::CreateSpotShadowSampler(ID3D11Device* Device)
{
	D3D11_SAMPLER_DESC ShadowSamplerDesc{};
	ShadowSamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.BorderColor[0] = 0.0f;
	ShadowSamplerDesc.BorderColor[1] = 0.0f;
	ShadowSamplerDesc.BorderColor[2] = 0.0f;
	ShadowSamplerDesc.BorderColor[3] = 0.0f;
	ShadowSamplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	// 내가 지정한 값이랑 텍셀 값이랑 비교해서 작거나 같으면 참 
	ShadowSamplerDesc.ComparisonFunc = D3D11_COMPARISON_GREATER_EQUAL;
	// 밉맵 쓰는 경우 카메라 거리에 따라 접근할 수 있는 밉맵 최소, 최대 레벨
	ShadowSamplerDesc.MinLOD = .0f;
	ShadowSamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	if (FAILED(Device->CreateSamplerState(&ShadowSamplerDesc, &SpotShadowSampler)))
	{
		return false;
	}
	return true;
}

bool FShadowRenderer::CreateSpotShadowRasterizer(ID3D11Device* Device)
{
	D3D11_RASTERIZER_DESC ShadowRasterizerDesc{};
	ShadowRasterizerDesc.CullMode = D3D11_CULL_BACK;
	ShadowRasterizerDesc.DepthBias = 2;
	ShadowRasterizerDesc.DepthBiasClamp = 0.0f;
	ShadowRasterizerDesc.SlopeScaledDepthBias = 1.5f;
	ShadowRasterizerDesc.FillMode = D3D11_FILL_SOLID;
	ShadowRasterizerDesc.FrontCounterClockwise = false;
	ShadowRasterizerDesc.DepthClipEnable = TRUE;

	if (FAILED(Device->CreateRasterizerState(&ShadowRasterizerDesc, &SpotShadowRasterizerState)))
	{
		return false;
	}
	return true;
}

bool FShadowRenderer::CreateDirectionalShadowMap(ID3D11Device* Device)
{
	D3D11_TEXTURE2D_DESC ShadowMapDesc{};
	ShadowMapDesc.Width = DirectionalShadowMapSize * 2;
	ShadowMapDesc.Height = DirectionalShadowMapSize * 2;
	// SRV, DSV 둘다 사용해야하므로 TYPELESS
	ShadowMapDesc.Format = DXGI_FORMAT_R16_TYPELESS;
	ShadowMapDesc.ArraySize = 1;
	ShadowMapDesc.MipLevels = 1;
	ShadowMapDesc.SampleDesc.Count = 1;
	ShadowMapDesc.SampleDesc.Quality = 0;
	ShadowMapDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	ShadowMapDesc.CPUAccessFlags = 0;
	ShadowMapDesc.Usage = D3D11_USAGE_DEFAULT;

	if (FAILED(Device->CreateTexture2D(&ShadowMapDesc, nullptr, &DirectionalShadowMap)))
	{
		return false;
	}

	CSMAtlas.CreateCSMAtlas(DirectionalShadowMapSize * 2, CSMNum);
	return true;
}

bool FShadowRenderer::CreateDirectionalShadowDSV(ID3D11Device* Device)
{
	D3D11_DEPTH_STENCIL_VIEW_DESC ShadowDSVDesc{};
	ShadowDSVDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	ShadowDSVDesc.Format = DXGI_FORMAT_D16_UNORM;
	ShadowDSVDesc.Texture2D.MipSlice = 0;

	if (FAILED(Device->CreateDepthStencilView(DirectionalShadowMap, &ShadowDSVDesc, &DirectionalShadowDSV)))
	{
		return false;
	}
	return true;
}

bool FShadowRenderer::CreateDirectionalShadowSRV(ID3D11Device* Device)
{
	D3D11_SHADER_RESOURCE_VIEW_DESC ShadowSRVDesc{};
	ShadowSRVDesc.Format = DXGI_FORMAT_R16_UNORM;
	ShadowSRVDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	ShadowSRVDesc.Texture2D.MipLevels = 1;
	ShadowSRVDesc.Texture2D.MostDetailedMip = 0;

	if (FAILED(Device->CreateShaderResourceView(DirectionalShadowMap, &ShadowSRVDesc, &DirectionalShadowSRV)))
	{

		return false;
	}
	return true;
}

bool FShadowRenderer::CreateDirectionalShadowSampler(ID3D11Device* Device)
{
	//PS에서 직접 클리핑 해주긴 하지만 나중에 PCF적용하면 범위 밖 샘플링이 꼭 터짐.
	D3D11_SAMPLER_DESC ShadowSamplerDesc{};
	ShadowSamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	ShadowSamplerDesc.BorderColor[0] = 1.0f;
	ShadowSamplerDesc.BorderColor[1] = 1.0f;
	ShadowSamplerDesc.BorderColor[2] = 1.0f;
	ShadowSamplerDesc.BorderColor[3] = 1.0f;
	ShadowSamplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	// 내가 지정한 값이랑 텍셀 값이랑 비교해서 크거나 같으면 참 (reversed z) 
	ShadowSamplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	// 밉맵 쓰는 경우 카메라 거리에 따라 접근할 수 있는 밉맵 최소, 최대 레벨
	ShadowSamplerDesc.MinLOD = .0f;
	ShadowSamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	if (FAILED(Device->CreateSamplerState(&ShadowSamplerDesc, &DirectionalShadowSampler)))
	{
		return false;
	}
	return true;
}

bool FShadowRenderer::CreateDirectionalShadowRasterizer(ID3D11Device* Device)
{
	D3D11_RASTERIZER_DESC ShadowRasterizerDesc{};
	ShadowRasterizerDesc.CullMode = D3D11_CULL_BACK;
	ShadowRasterizerDesc.DepthBias = 1000;
	ShadowRasterizerDesc.DepthBiasClamp = 0.0f;
	ShadowRasterizerDesc.SlopeScaledDepthBias = 1.5f;
	ShadowRasterizerDesc.FillMode = D3D11_FILL_SOLID;
	ShadowRasterizerDesc.FrontCounterClockwise = false;
	ShadowRasterizerDesc.DepthClipEnable = FALSE;

	if (FAILED(Device->CreateRasterizerState(&ShadowRasterizerDesc, &DirectionalShadowRasterizerState)))
	{
		return false;
	}
	return true;
}



bool FShadowRenderer::CreateShadowVS(ID3D11Device* Device)
{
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

	Result = Device->CreateVertexShader(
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

	Result = Device->CreateInputLayout(
		ShadowInputLayoutDesc,
		ARRAYSIZE(ShadowInputLayoutDesc),
		VSBlob->GetBufferPointer(),
		VSBlob->GetBufferSize(),
		&ShadowInputLayout
	);

	if (FAILED(Result))
	{
		VSBlob->Release();
		return false;
	}

	VSBlob->Release();

	return true;
}


