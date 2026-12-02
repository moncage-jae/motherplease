#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "MPMiniGame1CameraShake.generated.h"

/** A short, sharp camera shake used when Tomas first manages to move. */
UCLASS()
class KUMAMARU_API UMPMiniGame1CameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UMPMiniGame1CameraShake(const FObjectInitializer& ObjectInitializer);
};
