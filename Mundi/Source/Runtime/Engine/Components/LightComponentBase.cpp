#include "pch.h"
#include "LightComponentBase.h"

IMPLEMENT_CLASS(ULightComponentBase)

BEGIN_PROPERTIES(ULightComponentBase)
	ADD_PROPERTY_RANGE(float, Intensity, "Light", 0.0f, 100.0f, true, "라이트의 강도입니다.")
	ADD_PROPERTY(FLinearColor, LightColor, "Light", true, "라이트의 색상입니다.")
END_PROPERTIES()

ULightComponentBase::ULightComponentBase()
{
	bWantsOnUpdateTransform = true;
	Intensity = 1.0f;
	LightColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);
}

ULightComponentBase::~ULightComponentBase()
{
}

const FLinearColor& ULightComponentBase::GetLightColor() const
{
	float R = std::pow(LightColor.R, 2.2);
	float G = std::pow(LightColor.G, 2.2);
	float B = std::pow(LightColor.B, 2.2);

	float Max = std::max({ R, G, B });

	// 0.5 0.5 0.5, 1.0 1.0 1.0은 똑같이 흰색인데 태양 밝기를 결정해버림.
	// 제일 큰 채널로 나눠서 상대 비율로 순수 색상만 저장
	if (Max > 1e-5f)
	{
		R /= Max;
		G /= Max;
		B /= Max;
	}

	// 위의 나눗셈만 하면 채도가 높아질 때 휘도가 낮아짐.
	// 휘도 정규화(색상변화에 따른 휘도 변화를 막기 위함)
	float Luma = 0.2126 * R + 0.7152 * G + 0.0722 * B;
	// 그냥 상대휘도로 나눠버리면 순수 파랑의 경우 값이 너무 튀어서 블룸 터져버림.
	// 현실 물리는 파장별 연속 스펙트럼으로 빛과 상호작용하지만, 렌더러에선 3개 파장만 다루므로
	// 파랑 채널 알베도 값이 높은 물체만 하이라이트 처맞은 것처럼 극단적으로 튐.
	// 그리고 모니터 자체적으로 가장 밝은 파란색의 상대휘도는 0.0722가 한계임.(인간 시감도 함수에 맞춰서 설계함)
	// 색역에 억지로 끼워맞추려고 톤매핑하면 결국 RG를 섞게되고 그럼 원하는 색도 안 나옴.
	// 실제 조명들은 보통 상대휘도가 0.35~0.9 범위에 있음 그래서 걍 보수적으로 0.25로 나눔
	float MinLuma = 0.25;

	float Denom = std::max(Luma, MinLuma);

	return FLinearColor(R, G, B)/Denom;
}

void ULightComponentBase::UpdateLightData()
{
	// 자식 클래스에서 오버라이드
}

void ULightComponentBase::OnSerialized()
{
	Super::OnSerialized();

}

void ULightComponentBase::DuplicateSubObjects()
{
	Super::DuplicateSubObjects();
}
