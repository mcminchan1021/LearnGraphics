#include "UEContainer.h"

/// <summary>
/// 추후 지역 라이트 새도우 처리할 때 수정해서 사용필요.
/// </summary>
struct FViewportInfo
{
	uint32 OffsetX;
	uint32 OffsetY;

	uint32 SizeX;
	uint32 SizeY;
};

class FAtlas
{
public:
	FAtlas() = default;
	~FAtlas() = default;

	//Viewport 정보 받아서 Offset 채워줌
	void CalculateAtlasOffset(FViewportInfo& ViewportInfo);

	// 정사각형 가정
	void CreateCSMAtlas(uint32 Size, uint32 MapNum);
	void ChangeCSMAtlasMapSize(uint32 Index, uint32 Size);
	FViewportInfo GetCSMAtlasViewportInfo(uint32 Index);
private:
	float CalculateMinAspect(FViewportInfo& FreeNode, FViewportInfo& ViewportInfo, bool* bIsHorizontal);
	void SplitNode(FViewportInfo& NodeToSplit, FViewportInfo& ViewportInfo, bool bIsHorizontal);

	TArray<FViewportInfo> ViewportInfoList;
	TArray<FViewportInfo> FreeList;
};