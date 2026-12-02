#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MPGameSettings.generated.h"

class UMPGameFlowData;
class UMPSpeakerData;
class UMPDialogueWidget;

//Project Settings > Game > MP Game 에서 편집 (DefaultGame.ini에 저장)
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MP Game"))
class KUMAMARU_API UMPGameSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UPROPERTY(Config, EditAnywhere, Category = "Game Flow")
    TSoftObjectPtr<UMPGameFlowData> GameFlowData;

    UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
    TSoftObjectPtr<UMPSpeakerData> SpeakerData;

    UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
    TSoftClassPtr<UMPDialogueWidget> DialogueWidgetClass;  //대사를 듣는 위젯이 없으면 이 위젯을 만들어 띄움
};
