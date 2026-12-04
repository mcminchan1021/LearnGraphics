#include "D3D11RHI.h"
#include <d3d11.h>

struct FBloomPass
{
public:

	FBloomPass() = default;
	~FBloomPass();
	void Initialize(D3D11RHI* InDeivce, uint32 Width, uint32 Height);
	void Resize(D3D11RHI* InDeivce, uint32 Width, uint32 Height);

	ID3D11ShaderResourceView* GetBloomSRV() const { return BloomSRVs[0]; }
	void RenderBloomPass(D3D11RHI* InDevice);

	void Release();
private:
	static constexpr uint32 MIP_COUNT = 6;
	ID3D11Texture2D* BloomTexture = nullptr;
	ID3D11RenderTargetView* BloomRTVs[MIP_COUNT];
	ID3D11ShaderResourceView* BloomSRVs[MIP_COUNT];
	ID3D11BlendState* BloomBlendState = nullptr;

	uint32 Mip0Width = 0;
	uint32 Mip0Height = 0;
};