#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MPInputSettings.generated.h"

class UInputMappingContext;

//Project Settings > Game > MP Input 에서 편집 (DefaultGame.ini에 저장)
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MP Input"))
class KUMAMARU_API UMPInputSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    //대사 재생 중 Exclusive로 Push할 IMC
    UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
    TSoftObjectPtr<UInputMappingContext> DialogueContext;

    UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
    int32 DialogueContextPriority = 100;
};
