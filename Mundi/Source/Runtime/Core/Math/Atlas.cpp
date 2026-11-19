#include "pch.h"
#include "Atlas.h"

void FAtlas::CalculateAtlasOffset(FViewportInfo& ViewportInfo)
{
	// 아틀라스에 맵을 넣고 남은 공간이 최소인 Offset을(Best-Fit) 저장할 것임
	uint32 MinArea = UINT_MAX;
	float MinAspect = D3D11_FLOAT32_MAX;
	// best fit으로 정해진 분할 대상 노드
	FViewportInfo BestNode;
	// bestNode의 FreeList에서의 인덱스(삭제 위해 필요)
	int BestIndex = -1;
	// 아틀라스에서의 위치를 찾음
	bool bFound = false;
	// best fit으로 정해진 Node를 어느 축으로 자를지 결정
	bool bIsHorizontalBest = false;


	for (int Index = 0; Index < FreeList.Num(); Index++)
	{
		FViewportInfo& FreeNode = FreeList[Index];
		if (FreeNode.SizeX >= ViewportInfo.SizeX && FreeNode.SizeY >= ViewportInfo.SizeY)
		{
			bFound = true;
			// 남은 공간의 넓이
			uint32 BinArea = ViewportInfo.SizeY * (FreeNode.SizeX - ViewportInfo.SizeX) + FreeNode.SizeX * (FreeNode.SizeY - ViewportInfo.SizeY);
			bool bIsHorizontal;
			float Aspect = CalculateMinAspect(FreeNode, ViewportInfo, &bIsHorizontal);

			if (BinArea < MinArea || (BinArea == MinArea && MinAspect > Aspect))
			{
				MinArea = BinArea;
				BestNode = FreeNode;
				MinAspect = Aspect;
				bIsHorizontalBest = bIsHorizontal;
				BestIndex = Index;

			}
		}
	}

	if (bFound)
	{
		ViewportInfo.OffsetX = BestNode.OffsetX;
		ViewportInfo.OffsetY = BestNode.OffsetY;
		// BestNode FreeList에서 삭제
		std::swap(FreeList[BestIndex], FreeList.back());
		FreeList.pop_back();
		// 노드를 분할해서 다시 FreeList에 저장
		SplitNode(BestNode, ViewportInfo, bIsHorizontalBest);
	}
}

void FAtlas::CreateCSMAtlas(uint32 Size, uint32 MapNum)
{
	ViewportInfoList.SetNum(MapNum);

	if (MapNum % 4 != 0)
	{
		UE_LOG(ERROR, "FAtlas:CreateCSMAtlas: Not Square");
	}
	uint32 HalfNum = MapNum / 2;
	uint32 MapSize = Size / HalfNum;

	for (int HIndex = 0; HIndex < HalfNum; HIndex++)
	{
		for (int VIndex = 0; VIndex < HalfNum; VIndex++)
		{
			ViewportInfoList[HIndex * 2 + VIndex].OffsetX = HIndex * MapSize;
			ViewportInfoList[HIndex * 2 + VIndex].OffsetY = VIndex * MapSize;
			ViewportInfoList[HIndex * 2 + VIndex].SizeX = MapSize;
			ViewportInfoList[HIndex * 2 + VIndex].SizeY = MapSize;
		}
	}
}

void FAtlas::ChangeCSMAtlasMapSize(uint32 Index, uint32 Size)
{
	if (ViewportInfoList.Num() <= Index)
	{
		UE_LOG(ERROR, "FAtlas::ChangeCSMAtlasMapSize: Out of Bound");
	}
	ViewportInfoList[Index].SizeX = Size;
	ViewportInfoList[Index].SizeY = Size;
}

FViewportInfo FAtlas::GetCSMAtlasViewportInfo(uint32 Index)
{
	if (ViewportInfoList.Num() <= Index)
	{
		UE_LOG(ERROR, "FAtlas::ChangeCSMAtlasMapSize: Out of Bound");
		return FViewportInfo();
	}
	return ViewportInfoList[Index];
}

float FAtlas::CalculateMinAspect(FViewportInfo& FreeNode, FViewportInfo& ViewportInfo, bool* bIsHorizontal)
{
	// 수평으로 잘랐을 때 위쪽 직사각형 종횡비
	float HorizontalTopWidth = FreeNode.SizeX - ViewportInfo.SizeX;
	float HorizontalTopHeight = ViewportInfo.SizeY;
	float HorizontalAspectTop = std::min(HorizontalTopWidth, HorizontalTopHeight) / std::max(HorizontalTopWidth, HorizontalTopHeight);

	// 수평으로 잘랐을 때 아래쪽 직사각형 종횡비
	float HorizontalBottomWidth = FreeNode.SizeX;
	float HorizontalBottomHeight = FreeNode.SizeY - ViewportInfo.SizeY;
	float HorizontalAspectBottom = std::min(HorizontalBottomWidth, HorizontalBottomHeight) / std::max(HorizontalBottomWidth, HorizontalBottomHeight);

	// 수평으로 잘랐을때 종횡비 최댓값
	float HorizontalAspect = std::max(HorizontalAspectTop, HorizontalAspectBottom);


	// 수직으로 잘랐을 때 왼쪽 직사각형 종횡비
	float VerticalLeftWidth = ViewportInfo.SizeX;
	float VerticalLeftHeight = FreeNode.SizeY - ViewportInfo.SizeY; //HorizontalBottomHeight랑 중복되는데 헷갈릴까봐 따로 저장
	float VerticalAspectLeft = std::min(VerticalLeftWidth, VerticalLeftHeight) / std::max(VerticalLeftWidth, VerticalLeftHeight);

	// 수직으로 잘랐을 때 오른쪽 직사각형 종횡비
	float VerticalRightWidth = FreeNode.SizeX - ViewportInfo.SizeX;
	float VerticalRightHeight = FreeNode.SizeY;
	float VerticalAspectRight = std::min(VerticalRightWidth, VerticalRightHeight) / std::max(VerticalRightWidth, VerticalRightHeight);

	// 수직으로 잘랐을 때 종횡비 최댓값
	float VerticalAspect = std::max(VerticalAspectLeft, VerticalAspectRight);

	// 수평으로 잘랐을 때가 더 나은 경우
	if (VerticalAspect >= HorizontalAspect)
	{
		*bIsHorizontal = true;
		return HorizontalAspect;
	}
	// 수직으로 자르는 경우
	else
	{
		*bIsHorizontal = false;
		return VerticalAspect;
	}
}

void FAtlas::SplitNode(FViewportInfo& NodeToSplit, FViewportInfo& ViewportInfo, bool bIsHorizontal)
{
	if (bIsHorizontal)
	{
		FViewportInfo HorizontalTop;
		HorizontalTop.OffsetX = NodeToSplit.OffsetX + ViewportInfo.SizeX;
		HorizontalTop.OffsetY = NodeToSplit.OffsetY;
		HorizontalTop.SizeX = NodeToSplit.SizeX - ViewportInfo.SizeX;
		HorizontalTop.SizeY = ViewportInfo.SizeY;

		FViewportInfo HorizontalBottom;
		HorizontalBottom.OffsetX = NodeToSplit.OffsetX;
		HorizontalBottom.OffsetY = NodeToSplit.OffsetY + ViewportInfo.SizeY;
		HorizontalBottom.SizeX = NodeToSplit.SizeX;
		HorizontalBottom.SizeY = NodeToSplit.SizeY - ViewportInfo.SizeY;

		if (HorizontalTop.SizeX > 0 && HorizontalTop.SizeY > 0)
		{
			FreeList.Add(HorizontalTop);
		}
		if (HorizontalBottom.SizeX > 0 && HorizontalBottom.SizeY > 0)
		{
			FreeList.Add(HorizontalBottom);
		}
	}
	else
	{
		FViewportInfo VerticalLeft;
		VerticalLeft.OffsetX = NodeToSplit.OffsetX;
		VerticalLeft.OffsetY = NodeToSplit.OffsetY + ViewportInfo.SizeY;
		VerticalLeft.SizeX = ViewportInfo.SizeX;
		VerticalLeft.SizeY = NodeToSplit.SizeY - ViewportInfo.SizeY;

		FViewportInfo VerticalRight;
		VerticalRight.OffsetX = NodeToSplit.OffsetX + ViewportInfo.SizeX;
		VerticalRight.OffsetY = NodeToSplit.OffsetY;
		VerticalRight.SizeX = NodeToSplit.SizeX - ViewportInfo.SizeX;
		VerticalRight.SizeY = NodeToSplit.SizeY;

		if (VerticalLeft.SizeX > 0 && VerticalLeft.SizeY > 0)
		{
			FreeList.Add(VerticalLeft);
		}
		if (VerticalRight.SizeX > 0 && VerticalRight.SizeY > 0)
		{
			FreeList.Add(VerticalRight);
		}
	}
}
