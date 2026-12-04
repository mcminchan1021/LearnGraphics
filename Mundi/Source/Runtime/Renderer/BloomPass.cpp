#include "pch.h"
#include "BloomPass.h"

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
	UShader* BloomPassPS = UResourceManager::GetInstance().Load<UShader>("Shaders/Pass/BloomPass_PS.hlsl");

	InDevice->PrepareShader(FullScreenTriangleVS, BloomPassPS);

	InDevice->PSSetClampSampler(0);

	ID3D11ShaderResourceView* CurrentSRV = InDevice->GetCurrentSourceSRV();

	for (int MipIndex = 0; MipIndex < MIP_COUNT; MipIndex++)
	{

		DeviceContext->OMSetRenderTargets(1, &BloomRTVs[MipIndex], nullptr);

		uint32 VPWidth = Mip0Width >> MipIndex;
		uint32 VPHeight = Mip0Height >> MipIndex;
		InDevice->SetViewport(VPWidth, VPHeight);

		DeviceContext->PSSetShaderResources(0, 1, &CurrentSRV);

		CurrentSRV = BloomSRVs[MipIndex];
		//텍셀 사이즈 상수버퍼 넘겨줘야함
	}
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