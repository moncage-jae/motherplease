#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MPMiniGame1Widget.generated.h"

//모양은 BP에서. 미니게임이 아래 이벤트를 부름
UCLASS(Abstract, Blueprintable)
class KUMAMARU_API UMPMiniGame1Widget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintImplementableEvent, Category = "MiniGame1")
    void ShowInstruction(const FText& Instruction);         //InstructionSeconds(기본 2.5초) 동안 보였다가 사라지게

    UFUNCTION(BlueprintImplementableEvent, Category = "MiniGame1")
    void UpdateCountdown(int32 RemainingSeconds, bool bVisible);

    UFUNCTION(BlueprintImplementableEvent, Category = "MiniGame1")
    void PlayFailureFade();                                 //검게 덮기 (재시작 전)

    UFUNCTION(BlueprintImplementableEvent, Category = "MiniGame1")
    void ResetOverlay();                                    //안내·카운트다운·페이드 모두 숨김
};
