#include "pch.h"
#include "BloomPass.h"

FBloomPass::~FBloomPass()
{
	Release();
}

void FBloomPass::Initialize(D3D11RHI* InDevice, uint32 Width, uint32 Height)
{
	D3D11_TEXTURE2D_DESC TexDesc{};
	TexDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
	TexDesc.CPUAccessFlags = 0;
	TexDesc.Format = DXGI_FORMAT_R11G11B10_FLOAT;
	TexDesc.Height = Mip0Height = Height >> 1;
	TexDesc.Width = Mip0Width = Width >> 1;
	// 밉레벨에 맞춰 알아서 거듭제곱으로 나누면서 텍스처 만들어준다.
	TexDesc.MipLevels = MIP_COUNT;
	TexDesc.Usage = D3D11_USAGE_DEFAULT;
	TexDesc.SampleDesc.Count = 1;
	TexDesc.ArraySize = 1;
	
	ID3D11Device* Device = InDevice->GetDevice();
	Device->CreateTexture2D(&TexDesc, nullptr, &BloomTexture);
	for (int Index = 0; Index < MIP_COUNT; Index++)
	{
		D3D11_RENDER_TARGET_VIEW_DESC RTVDesc{};
		RTVDesc.Texture2D.MipSlice = Index;
		RTVDesc.Format = TexDesc.Format;
		RTVDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
		
		Device->CreateRenderTargetView(BloomTexture, &RTVDesc, &BloomRTVs[Index]);

		D3D11_SHADER_RESOURCE_VIEW_DESC SRVDesc{};
		SRVDesc.Format = TexDesc.Format;
		SRVDesc.Texture2D.MipLevels = 1;
		SRVDesc.Texture2D.MostDetailedMip = Index;
		SRVDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		Device->CreateShaderResourceView(BloomTexture, &SRVDesc, &BloomSRVs[Index]);
	}

	D3D11_BLEND_DESC BlendDesc{};

	BlendDesc.RenderTarget[0].BlendEnable = true;
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	BlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	BlendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	BlendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	BlendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	BlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	Device->CreateBlendState(&BlendDesc, &BloomBlendState);
}

void FBloomPass::Resize(D3D11RHI* InDeivce, uint32 Width, uint32 Height)
{

}

void FBloomPass::RenderBloomPass(D3D11RHI* InDevice)
{
	ID3D11DeviceContext* DeviceContext = InDevice->GetDeviceContext();

	InDevice->OMSetDepthStencilState(EComparisonFunc::Always);
	UShader* FullScreenTriangleVS = UResourceManager::GetInstance().Load<UShader>("Shaders/Utility/FullScreenTriangle_VS.hlsl");
	UShader* BloomPassDownPS = UResourceManager::GetInstance().Load<UShader>("Shaders/Pass/BloomPassDown_PS.hlsl");
	UShader* BloooPassUpPS = UResourceManager::GetInstance().Load<UShader>("Shaders/Pass/BloomPassUp_PS.hlsl");
	InDevice->PrepareShader(FullScreenTriangleVS, BloomPassDownPS);

	InDevice->PSSetClampSampler(0);

	ID3D11ShaderResourceView* CurrentSRV = InDevice->GetCurrentSourceSRV();

	ID3D11ShaderResourceView* NullSRV = nullptr;
	DeviceContext->PSSetShaderResources(1, 1, &NullSRV);
	for (int MipIndex = 0; MipIndex < MIP_COUNT; MipIndex++)
	{

		DeviceContext->OMSetRenderTargets(1, &BloomRTVs[MipIndex], nullptr);

		uint32 VPWidth = Mip0Width >> MipIndex;
		uint32 VPHeight = Mip0Height >> MipIndex;
		D3D11_VIEWPORT VP{};
		VP.TopLeftX = VP.TopLeftY = 0;
		VP.Width = VPWidth;
		VP.Height = VPHeight;
		VP.MinDepth = 0;
		VP.MaxDepth = 1;
		DeviceContext->RSSetViewports(1, &VP);

		DeviceContext->PSSetShaderResources(0, 1, &CurrentSRV);

		CurrentSRV = BloomSRVs[MipIndex];
		
		FBloomConstants BloomConstants;
		BloomConstants.TexelSize.X = 1.0f / (VPWidth << 1);
		BloomConstants.TexelSize.Y = 1.0f / (VPHeight << 1);

		InDevice->SetAndUpdateConstantBuffer(BloomConstants);

		InDevice->DrawFullScreenQuad();
	}

	InDevice->PrepareShader(FullScreenTriangleVS, BloooPassUpPS);
	InDevice->GetDeviceContext()->OMSetBlendState(BloomBlendState, nullptr, 0xffffffff);
	for (int MipIndex = MIP_COUNT - 2; MipIndex >= 0; MipIndex--)
	{
		ID3D11ShaderResourceView* NullSRV = nullptr;
		DeviceContext->PSSetShaderResources(0, 1, &NullSRV);
		DeviceContext->OMSetRenderTargets(1, &BloomRTVs[MipIndex], nullptr);

		uint32 VPWidth = Mip0Width >> MipIndex;
		uint32 VPHeight = Mip0Height >> MipIndex;
		D3D11_VIEWPORT VP{};
		VP.TopLeftX = VP.TopLeftY = 0;
		VP.Width = VPWidth;
		VP.Height = VPHeight;
		VP.MinDepth = 0;
		VP.MaxDepth = 1;
		DeviceContext->RSSetViewports(1, &VP);

		DeviceContext->PSSetShaderResources(0, 1, &BloomSRVs[MipIndex + 1]);

		InDevice->DrawFullScreenQuad();
	}
	InDevice->OMSetBlendState(false);
}

void FBloomPass::Release()
{
	for (int Index = 0; Index < MIP_COUNT; Index++)
	{
		if (BloomSRVs[Index]) {BloomSRVs[Index]->Release();	BloomSRVs[Index] = nullptr;}
		if (BloomRTVs[Index]){ BloomRTVs[Index]->Release(); BloomRTVs[Index] = nullptr;}
	}
	if (BloomTexture) { BloomTexture->Release();	BloomTexture = nullptr; }
	if (BloomBlendState) { BloomBlendState->Release();	BloomBlendState = nullptr; }
}