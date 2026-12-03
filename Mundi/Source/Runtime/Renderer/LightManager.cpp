#include "pch.h"
#include "LightManager.h"
#include "AmbientLightComponent.h"
#include "DirectionalLightComponent.h"
#include "SpotLightComponent.h"
#include "PointLightComponent.h"
#include "D3D11RHI.h"

#define NUM_POINT_LIGHT_MAX 256
#define NUM_SPOT_LIGHT_MAX 256
FLightManager::~FLightManager()
{
	Release();
}
void FLightManager::Initialize(D3D11RHI* RHIDevice)
{
	if (!PointLightBuffer)
	{
		RHIDevice->CreateStructuredBuffer(sizeof(FPointLightInfo), NUM_POINT_LIGHT_MAX, nullptr, &PointLightBuffer);
		RHIDevice->CreateStructuredBufferSRV(PointLightBuffer, &PointLightBufferSRV);
	}
	if (!SpotLightBuffer)
	{
		RHIDevice->CreateStructuredBuffer(sizeof(FSpotLightInfo), NUM_SPOT_LIGHT_MAX, nullptr, &SpotLightBuffer);
		RHIDevice->CreateStructuredBufferSRV(SpotLightBuffer, &SpotLightBufferSRV);
	}
}
void FLightManager::Release()
{
	if (PointLightBuffer)
	{
		PointLightBuffer->Release();
		PointLightBuffer = nullptr;
	}
	if (PointLightBufferSRV)
	{
		PointLightBufferSRV->Release();
		PointLightBufferSRV = nullptr;
	}

	if (SpotLightBuffer)
	{
		SpotLightBuffer->Release();
		SpotLightBuffer = nullptr;
	}
	if (SpotLightBufferSRV)
	{
		SpotLightBufferSRV->Release();
		SpotLightBufferSRV = nullptr;
	}
}

void FLightManager::UpdateLightBuffer(D3D11RHI* RHIDevice)
{
	if (!PointLightBuffer)
	{
		Initialize(RHIDevice);
	}
	
	FLightBufferType LightBuffer{};
	int PointLightNum = 0;
	int SpotLightNum = 0;
	
	if (AmbientLightList.Num() > 0)
	{
		if (AmbientLightList[0]->IsVisible()&&
			AmbientLightList[0]->GetOwner()->IsActorVisible())
		{
			LightBuffer.AmbientLight = AmbientLightList[0]->GetLightInfo();
		}
	}
	
	if (DirectionalLightList.Num() > 0)
	{
		if (DirectionalLightList[0]->IsVisible() &&
			DirectionalLightList[0]->GetOwner()->IsActorVisible())
		{
			LightBuffer.DirectionalLight = DirectionalLightList[0]->GetLightInfo();
		}
	}
	
	
	{
		PointLightInfoList.clear();
		PointLightNum = PointLightList.Num();

		for (int Index = 0; Index < PointLightNum ; Index++)
		{
			if (PointLightList[Index]->IsVisible()&&
				PointLightList[Index]->GetOwner()->IsActorVisible())
			{
				PointLightInfoList.Add(PointLightList[Index]->GetLightInfo());
			}
		}
		RHIDevice->UpdateStructuredBuffer(PointLightBuffer, PointLightInfoList.data(), PointLightNum * sizeof(FPointLightInfo));
	}
	
	
	{
		SpotLightInfoList.clear();
		SpotLightNum = SpotLightList.Num();
		for (int Index = 0; Index < SpotLightNum ; Index++)
		{
			if (SpotLightList[Index]->IsVisible()&&
				SpotLightList[Index]->GetOwner()->IsActorVisible())
			{
				SpotLightInfoList.Add(SpotLightList[Index]->GetLightInfo());
			}
		}
	
		RHIDevice->UpdateStructuredBuffer(SpotLightBuffer, SpotLightInfoList.data(), 
			SpotLightNum * sizeof(FSpotLightInfo));
	
	}
	
	LightBuffer.PointLightCount = PointLightNum;
	LightBuffer.SpotLightCount = SpotLightNum;
	
	//슬롯 재활용 하고싶을 시 if문 밖으로 빼서 매 프레임 세팅 해줘야함.
	RHIDevice->SetAndUpdateConstantBuffer(LightBuffer);
	
	ID3D11ShaderResourceView* SRVList[2]{ PointLightBufferSRV, SpotLightBufferSRV };
	
	//Gouraud shader 사용 여부로 아래 세팅 분기도 가능, 일단 둘다 바인딩함
	RHIDevice->GetDeviceContext()->PSSetShaderResources(3, 2, SRVList);
	RHIDevice->GetDeviceContext()->VSSetShaderResources(3, 2, SRVList);
	
	
}


void FLightManager::ClearAllLightList()
{
	AmbientLightList.clear();
	DirectionalLightList.clear();
	PointLightList.clear();
	SpotLightList.clear();

	//업데이트 시에만 clear하고 다시 수집할 실제 데이터 리스트
	PointLightInfoList.clear();
	SpotLightInfoList.clear();

	//이미 레지스터된 라이트인지 확인하는 용도
	LightComponentList.clear();
}

FDirectionalLightInfo FLightManager::GetDirectionalLightInfo() const
{
	if (DirectionalLightList.Num() > 0)
		return DirectionalLightList[0]->GetLightInfo();
	else
		return FDirectionalLightInfo();
}

FVector FLightManager::GetDirectionalLightDirection()
{
	if (DirectionalLightList.Num() > 0)
		return DirectionalLightList[0]->GetLightDirection(); 
	else 
		return FVector::Zero(); 
}

void FLightManager::RegisterLight(USpotLightComponent* LightComponent)
{
	if (LightComponentList.Contains(LightComponent))
	{
		return;
	}
	SpotLightList.Add(LightComponent);
	LightComponentList.Add(LightComponent);
}

void FLightManager::RegisterLight(UAmbientLightComponent* LightComponent)
{
	if (LightComponentList.Contains(LightComponent))
	{
		return;
	}
	AmbientLightList.Add(LightComponent);
	LightComponentList.Add(LightComponent);
}

void FLightManager::RegisterLight(UPointLightComponent* LightComponent)
{
	if (LightComponentList.Contains(LightComponent))
	{
		return;
	}
	PointLightList.Add(LightComponent);
	LightComponentList.Add(LightComponent);
}

void FLightManager::RegisterLight(UDirectionalLightComponent* LightComponent)
{
	if (LightComponentList.Contains(LightComponent))
	{
		return;
	}
	DirectionalLightList.Add(LightComponent);
	LightComponentList.Add(LightComponent);
}


void FLightManager::DeRegisterLight(USpotLightComponent* LightComponent)
{
	SpotLightList.Remove(LightComponent);
	LightComponentList.Remove(LightComponent);
}

void FLightManager::DeRegisterLight(UPointLightComponent* LightComponent)
{
	PointLightList.Remove(LightComponent);
	LightComponentList.Remove(LightComponent);
}

void FLightManager::DeRegisterLight(UDirectionalLightComponent* LightComponent)
{
	DirectionalLightList.Remove(LightComponent);
	LightComponentList.Remove(LightComponent);
}

void FLightManager::DeRegisterLight(UAmbientLightComponent* LightComponent)
{
	AmbientLightList.Remove(LightComponent);
	LightComponentList.Remove(LightComponent);
}
