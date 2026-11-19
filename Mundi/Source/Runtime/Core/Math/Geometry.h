#include "UEContainer.h"

#include "vector.h"

struct FSphere
{
	FVector Center;
	float Radius;
};
struct FGeometry
{
	FGeometry() = default;
	~FGeometry() = default;

	static FSphere CalculateSphereCenterRadius(const TArray<FVector>& NearPoints, const TArray<FVector>& FarPoints)
	{
		// (f-c)^2 + f^2k^2 = (c-n)^2 + n^2+k^2 -> f^2-2fc+f^2k^2 = n^2-2nc+n^2k^2 -> c(2f-2n) = f^2+f^2k^2 - n^2-n^2k^2 -> (1+k^2)(f+n)(f-n)/2(f-n) 
	//->(1+k^2)(f+n)/2

		if (NearPoints.Num() != 4 || FarPoints.Num() != 4)
		{
			UE_LOG(ERROR, "FFrustum::CalculateSphereCenterRadius: Not Frustum");
			return FSphere();
		}

		FSphere Result;

		FVector NearPointOnForward = (NearPoints[0] + NearPoints[1] + NearPoints[2] + NearPoints[3]) / 4;
		FVector FarPointOnForward = (FarPoints[0] + FarPoints[1] + FarPoints[2] + FarPoints[3]) / 4;
		FVector Forward = FarPointOnForward - NearPointOnForward;

		float RatioCofactor = (NearPoints[0] - NearPointOnForward).SizeSquared() / NearPointOnForward.SizeSquared();

		Result.Center = (NearPointOnForward + FarPointOnForward) * (1 + RatioCofactor) / 2.0f;
		Result.Radius = (NearPoints[0] - Result.Center).Size();

		if (FVector::Dot((Result.Center - FarPointOnForward), Forward) >= 0)
		{
			Result.Center = FarPointOnForward;
			Result.Radius = (FarPoints[0] - Result.Center).Size();
		}
		

		return Result;
	}
};