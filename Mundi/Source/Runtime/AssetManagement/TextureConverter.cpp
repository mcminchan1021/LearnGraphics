/**
 * @file TextureConverter.cpp
 * @brief DirectXTex를 사용한 텍스처 변환 유틸리티 구현
 */

#include "pch.h"
#include "TextureConverter.h"
#include <DirectXTex.h>
#include <algorithm>

std::wstring FTextureConverter::ConvertToWFilePath(const FString& FilePath)
{
	int needed = ::MultiByteToWideChar(CP_UTF8, 0, FilePath.c_str(), -1, nullptr, 0);
	std::wstring WFilePath;
	if (needed > 0)
	{
		WFilePath.resize(needed - 1);
		::MultiByteToWideChar(CP_UTF8, 0, FilePath.c_str(), -1, WFilePath.data(), needed);
	}
	else
	{
		int needA = ::MultiByteToWideChar(CP_ACP, 0, FilePath.c_str(), -1, nullptr, 0);
		if (needA > 0)
		{
			WFilePath.resize(needA - 1);
			::MultiByteToWideChar(CP_ACP, 0, FilePath.c_str(), -1, WFilePath.data(), needA);
		}
	}
	return WFilePath;
}

bool FTextureConverter::ConvertToDDS(
	const FString& SourcePath,
	const FString& OutputPath,
	bool bSRGB)
{
	using namespace DirectX;

	
	// 1. 원본 이미지 로드
	std::wstring WSourcePath = UTF8ToWide(SourcePath);
	std::filesystem::path SourceFile(WSourcePath);

	if (!std::filesystem::exists(SourceFile))
	{
		UE_LOG("[TextureConverter] Source file not found: %s", SourcePath.c_str());
		return false;
	}

	TexMetadata metadata;
	ScratchImage image;

	// 파일 확장자에 따라 로드
	std::wstring ext = SourceFile.extension().wstring();
	std::transform(ext.begin(), ext.end(), ext.begin(), ::towlower);

	HRESULT hr = E_FAIL;

	if (ext == L".dds")
	{
		// 이미 DDS 포맷이면 변환 불필요
		return true;
	}
	else if (ext == L".tga")
	{
		hr = LoadFromTGAFile(WSourcePath.c_str(), &metadata, image);
	}
	else if (ext == L".hdr")
	{
		hr = LoadFromHDRFile(WSourcePath.c_str(), &metadata, image);
	}
	else
	{
		WIC_FLAGS WicFlags = bSRGB ? WIC_FLAGS_NONE : WIC_FLAGS_IGNORE_SRGB;
		// 일반적인 포맷(PNG, JPG, BMP 등)은 WIC 사용
		hr = LoadFromWICFile(WSourcePath.c_str(), WicFlags, &metadata, image);
	}

	if (FAILED(hr))
	{
		UE_LOG("[TextureConverter] Failed to load source image: %s (HRESULT: 0x%08X)",
		       SourcePath.c_str(), hr);
		return false;
	}

	DXGI_FORMAT Format = GetRecommendedFormat(true, bSRGB); // 알파는 일단 true로 가정

	TEX_FILTER_FLAGS FilterFlags = bSRGB ? TEX_FILTER_DEFAULT | TEX_FILTER_SRGB : TEX_FILTER_DEFAULT;

	// 2. 블록 압축 사용 시 4픽셀 정렬로 리사이즈
	if (IsCompressed(Format))
	{
		size_t width = metadata.width;
		size_t height = metadata.height;

		// 4의 배수로 올림
		size_t alignedWidth = (width + 3) & ~3;
		size_t alignedHeight = (height + 3) & ~3;

		if (width != alignedWidth || height != alignedHeight)
		{
			UE_LOG("[TextureConverter] Resizing %s from %dx%d to %dx%d for block compression",
			       SourcePath.c_str(), (int)width, (int)height,
			       (int)alignedWidth, (int)alignedHeight);

			
			ScratchImage resized;
			hr = Resize(image.GetImages(), image.GetImageCount(), metadata,
			            alignedWidth, alignedHeight, FilterFlags, resized);

			if (SUCCEEDED(hr))
			{
				image = std::move(resized);
				metadata = image.GetMetadata();
			}
			else
			{
				UE_LOG("[TextureConverter] Warning: Resize failed, continuing with original size");
			}
		}
	}

	// 3. 필요 시 밉맵 생성
	ScratchImage mipChain;
	if (bShouldGenerateMipmaps && metadata.mipLevels == 1)
	{
		hr = GenerateMipMaps(image.GetImages(), image.GetImageCount(), metadata,
		                     FilterFlags, 0, mipChain);
		if (SUCCEEDED(hr))
		{
			image = std::move(mipChain);
			metadata = image.GetMetadata();
		}
	}

	// 4. 대상 포맷으로 압축
	ScratchImage compressed;
	if (IsCompressed(Format))
	{
		TEX_COMPRESS_FLAGS CompressFlags = bSRGB ? TEX_COMPRESS_PARALLEL | TEX_COMPRESS_DITHER | TEX_COMPRESS_SRGB : TEX_COMPRESS_PARALLEL | TEX_COMPRESS_DITHER;
		// 빠른 멀티스레드 압축
		hr = Compress(image.GetImages(), image.GetImageCount(), metadata,
		              Format, CompressFlags,
		              TEX_THRESHOLD_DEFAULT, compressed);

		if (FAILED(hr))
		{
			UE_LOG("[TextureConverter] Compression failed: %s (HRESULT: 0x%08X)",
			       SourcePath.c_str(), hr);
			return false;
		}
	}
	else
	{
		// 비압축 포맷은 그냥 변환
		compressed = std::move(image);
	}

	// 5. 출력 경로 결정
	FString FinalOutputPath = OutputPath.empty() ? GetDDSCachePath(SourcePath) : OutputPath;
	EnsureCacheDirectoryExists(FinalOutputPath);

	// 6. DDS로 저장
	std::wstring WOutputPath = UTF8ToWide(FinalOutputPath);
	hr = SaveToDDSFile(compressed.GetImages(), compressed.GetImageCount(),
	                   compressed.GetMetadata(), DDS_FLAGS_NONE, WOutputPath.c_str());

	if (FAILED(hr))
	{
		UE_LOG("[TextureConverter] Failed to save DDS file: %s (HRESULT: 0x%08X)",
		       FinalOutputPath.c_str(), hr);
		return false;
	}

	UE_LOG("[TextureConverter] Successfully converted: %s -> %s",
	       SourcePath.c_str(), FinalOutputPath.c_str());
	return true;
}

bool FTextureConverter::ShouldRegenerateDDS(
	const FString& SourcePath,
	const FString& DDSPath)
{
	namespace fs = std::filesystem;

	// DDS 캐시 존재 여부 확인
	fs::path SourceFile(UTF8ToWide(SourcePath));
	fs::path DDSFile(UTF8ToWide(DDSPath));

	if (!fs::exists(DDSFile))
	{
		return true; // 캐시가 없으면 재생성
	}

	if (!fs::exists(SourceFile))
	{
		return false; // 원본이 없으면 기존 캐시 사용
	}

	// 타임스탬프 비교
	auto SourceTime = fs::last_write_time(SourceFile);
	auto DDSTime = fs::last_write_time(DDSFile);

	// 원본이 캐시보다 최신이면 재생성
	return SourceTime > DDSTime;
}

FString FTextureConverter::GetDDSCachePath(const FString& SourcePath)
{
	// 1. 원본 경로 정규화 (백슬래시 -> 슬래시)
	FString NormalizedPath = NormalizePath(SourcePath);

	// 2. 이미 DDS 캐시 경로인지 확인
	if (NormalizedPath.find(GCacheDir) != FString::npos &&
		NormalizedPath.find(".dds") != FString::npos)
	{
		return NormalizedPath;
	}

	// 3. 경로 변환
	// (PathUtils::ConvertDataPathToCachePath가 절대/상대 경로 및 Data/ 접두사 처리를 모두 담당)
	FString CachePath = ConvertDataPathToCachePath(NormalizedPath);

	// 4. .dds 확장자 추가
	CachePath += ".dds";

	return NormalizePath(CachePath);
}

bool FTextureConverter::IsSupportedFormat(const FString& Extension)
{
	FString ext = Extension;
	std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

	static const std::unordered_set<FString> SupportedFormats = {
		".png", ".jpg", ".jpeg", ".bmp", ".tga", ".hdr", ".dds", ".tif", ".tiff"
	};

	return SupportedFormats.find(ext) != SupportedFormats.end();
}

void FTextureConverter::SetGenerateMipmaps(bool bGenerateMips)
{
	bShouldGenerateMipmaps = bGenerateMips;
}

DXGI_FORMAT FTextureConverter::GetRecommendedFormat(bool bHasAlpha, bool bSRGB)
{
	// BC3 (DXT5): 알파 포함 텍스처용 - 빠른 압축, 좋은 품질
	// BC1 (DXT1): 불투명 텍스처용 - 가장 빠른 압축, 작은 크기
	// BC7: 사용 가능하지만 매우 느림 (BC3보다 10~20배)

	// sRGB 포맷: Albedo/Albedo 텍스처용 (감마 보정)
	// Linear 포맷: Normal/Data 텍스처용 (데이터 그대로)

	if (bSRGB)
	{
		return bHasAlpha ? DXGI_FORMAT_BC3_UNORM_SRGB : DXGI_FORMAT_BC1_UNORM_SRGB;
	}
	else
	{
		return bHasAlpha ? DXGI_FORMAT_BC3_UNORM : DXGI_FORMAT_BC1_UNORM;
	}
}

void FTextureConverter::EnsureCacheDirectoryExists(const FString& CachePath)
{
	namespace fs = std::filesystem;

	fs::path Path(UTF8ToWide(CachePath));
	fs::path Directory = Path.parent_path();

	if (!Directory.empty() && !fs::exists(Directory))
	{
		std::error_code ec;
		fs::create_directories(Directory, ec);

		if (ec)
		{
			UE_LOG("[TextureConverter] Failed to create cache directory: %s",
			       WideToUTF8(Directory.wstring()).c_str());
		}
	}
}






bool SaveImageAsDDSTexture(const DirectX::Image& Image, const FString& TextureFilePath)
{

	HRESULT hr;

	DirectX::ScratchImage MipChain;
	hr = DirectX::GenerateMipMaps(Image, DirectX::TEX_FILTER_DEFAULT, 0, MipChain);

	if (FAILED(hr))
		return  false;

	DirectX::ScratchImage Compressed;
	hr = DirectX::Compress(
		MipChain.GetImages(),
		MipChain.GetImageCount(),
		MipChain.GetMetadata(),
		DXGI_FORMAT_BC1_UNORM,
		DirectX::TEX_COMPRESS_PARALLEL | DirectX::TEX_COMPRESS_UNIFORM,
		DirectX::TEX_THRESHOLD_DEFAULT,
		Compressed
	);
	if (FAILED(hr))
		return  false;

	

	return SUCCEEDED(DirectX::SaveToDDSFile(
		Compressed.GetImages(),
		Compressed.GetImageCount(),
		Compressed.GetMetadata(),
		DirectX::DDS_FLAGS_NONE,
		FTextureConverter::ConvertToWFilePath(TextureFilePath).c_str()
	));
}

bool LoadAsRGBA8(const FString& FileName, DirectX::ScratchImage& OutImageData)
{
	HRESULT hr = E_FAIL;

	std::wstring WFilePath = FTextureConverter::ConvertToWFilePath(FileName);
	
	std::wstring Ext = std::filesystem::path(FileName).extension().wstring();
	std::transform(Ext.begin(), Ext.end(), Ext.begin(), ::towlower);

	DirectX::ScratchImage RawImage;
	// tga라는 특정 포멧 (윈도우 OS에서 지원 안해서 따로 호출, 무조건 linear
	if (Ext == L".tga")
		hr = DirectX::LoadFromTGAFile(WFilePath.c_str(), nullptr, RawImage);
	// 윈도우 OS에서 지원하는 jpg, png 등의 포멧 통칭
	else
		// IGNORE_LINEAR : 쓰기함수에서 사용, 이미지 포멧 무시하고 감마 변환 없이 그대로 저장(메타데이터도 linear로 바꿈)
		// sRGB이미지에 OGNORE LINEAR쓰면 1/2.2제곱된 채로 저장돼서 나중에 읽을 때 문제생김
		hr = DirectX::LoadFromWICFile(WFilePath.c_str(), DirectX::WIC_FLAGS_IGNORE_SRGB, nullptr, RawImage);

	if (FAILED(hr))
	{
		return false;
	}

	if (RawImage.GetMetadata().format == DXGI_FORMAT_R8G8B8A8_UNORM)
	{
		// 얕은복사하고 RawImage 다 nullptr 참조하게 해버림
		OutImageData = std::move(RawImage);
		return true;
	}

	// 밉맵, 큐브맵은 서브리소스 여러장.
	// TEX_FILTER는 축소하거나 밉맵 생성할 때 보간, 가장자리 어캐할지
	// THRESHOLD는 아직 신경쓸 거 아님.
	// R32, R16같은 타입의 경우 비율 유지해서 (R,0,0,255)로 매핑함. 정수 포맷은 실패함
	return SUCCEEDED(DirectX::Convert(
		RawImage.GetImages(),
		RawImage.GetImageCount(),
		RawImage.GetMetadata(),
		DXGI_FORMAT_R8G8B8A8_UNORM,
		DirectX::TEX_FILTER_DEFAULT,
		DirectX::TEX_THRESHOLD_DEFAULT,
		OutImageData
	));

}
// static 
bool FTextureConverter::PackORMTexture(const FString& AOTextureFileName, const FString& RoughnessTextureFileName, const FString& MetalicTextureFileName, const FString& PackedTextureFileName)
{

	DirectX::ScratchImage AOScratchImage, RoughnessScratchImage, MetalicScratchImage;
	bool bHasAO = LoadAsRGBA8(AOTextureFileName, AOScratchImage);
	bool bHasRoughness = LoadAsRGBA8(RoughnessTextureFileName, RoughnessScratchImage);
	bool bHasMetalic = LoadAsRGBA8(MetalicTextureFileName, MetalicScratchImage);

	if (!bHasAO && !bHasRoughness && !bHasMetalic)
	{
		return false;
	}
	else
	{
		DirectX::Image PackedImage;
		// 밉맵레벨, 텍스처 배열 인덱스, 뎁스 슬라이스
		const DirectX::Image* AOImage = bHasAO ? AOScratchImage.GetImage(0, 0, 0) : nullptr;
		const DirectX::Image* RoughnessImage = bHasRoughness ? RoughnessScratchImage.GetImage(0, 0, 0) : nullptr;
		const DirectX::Image* MetalicImage = bHasMetalic ? MetalicScratchImage.GetImage(0, 0, 0) : nullptr;

		const DirectX::Image* Exist = bHasAO ? AOImage : (bHasRoughness ? RoughnessImage : (bHasMetalic ? MetalicImage : nullptr));

		// 일단 해상도 모두 동일하다고 가정.
		int Resolution[2]{ Exist->width, Exist->height };
		// 채널당 1바이트
		TArray<uint8_t> PackedData;
		PackedData.SetNum(Resolution[0] * Resolution[1] * 4);

		for (int Index = 0; Index < Resolution[0] * Resolution[1]; Index++)
		{
			// 채널당 1바이트 -> 픽셀당 4바이트 
			// r채널 참조 -> 4 * PixelIndex + 0
			// g채널 참조 -> 4 * PixelIndex + 1...
			// 만약 채널당 2바이트라면 uint8이 아니라 uint16써야함.
			// pixels가 uint8인 이유는 1바이트 단위로 주소연산하려고,
			PackedData[Index * 4 + 0] = AOImage ? AOImage->pixels[Index * 4 + 0] : 255;
			PackedData[Index * 4 + 1] = RoughnessImage ? RoughnessImage->pixels[Index * 4 + 0] : 255;
			PackedData[Index * 4 + 2] = MetalicImage ? MetalicImage->pixels[Index * 4 + 0] : 255;
			PackedData[Index * 4 + 3] = 255;
		}
		PackedImage.format = DXGI_FORMAT_R8G8B8A8_UNORM;
		// BC압축할 거라서 4의 해상도를 4의 배수로 맞춰준다
		PackedImage.width = (Resolution[0] + 3) & ~3;
		PackedImage.height = (Resolution[1] + 3) & ~3;
		PackedImage.pixels = PackedData.data();
		// 가로 바이트수
		PackedImage.rowPitch = 4 * PackedImage.width;
		// 높이 바이트수
		PackedImage.slicePitch = PackedImage.height * PackedImage.rowPitch;

		return SaveImageAsDDSTexture(PackedImage, PackedTextureFileName);
	}
	return false;
}

bool FTextureConverter::PackAlbedoTexture(const FString& AlbedoTextureFileName, const FString& OpactiyTextureFileName)
{
	return false;
}