#pragma once
#include "PrimitiveComponent.h"

class UShader;

class UMeshComponent : public UPrimitiveComponent
{
public:
    DECLARE_CLASS(UMeshComponent, UPrimitiveComponent)

    UMeshComponent();

    virtual void CollectShadowBatch(TArray<FMeshBatchElement>& OutMeshBatchElements) {};

protected:
    ~UMeshComponent() override;

public:
    void DuplicateSubObjects() override;
    DECLARE_DUPLICATE(UMeshComponent)
};