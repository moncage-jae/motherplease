#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystem/MPFlowTypes.h"
#include "MPMiniGameBase.generated.h"

class UInputMappingContext;
class UEnhancedInputComponent;
class UUserWidget;

//챕터 서브시스템이 Spawn → StartMiniGame → (FinishMiniGame) → Destroy
UCLASS(Abstract, Blueprintable)
class KUMAMARU_API AMPMiniGameBase : public AActor
{
    GENERATED_BODY()

public:
    AMPMiniGameBase();

    void StartMiniGame(FMPOnExecutionFinished OnFinished);
    void StopMiniGame();                        //챕터가 중간에 멈출 때. Skipped로 끝냄

    UFUNCTION(BlueprintCallable, Category = "MiniGame")
    void FinishMiniGame(EMPFinishResult Result);    //결과 보고 → 입력 해제 → 자기 Destroy

    UFUNCTION(BlueprintPure, Category = "MiniGame")
    bool IsMiniGameRunning() const { return bIsRunning; }

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    virtual void HandleMiniGameStarted() {}                         //자식 클래스가 게임 시작
    virtual void HandleMiniGameFinished(EMPFinishResult Result) {}  //자식 클래스가 정리
    virtual void SetupMiniGameInput(UEnhancedInputComponent* EnhancedInput) {}  //MiniGameContext의 액션 바인딩 (처음 한 번)

    UPROPERTY(EditDefaultsOnly, Category = "MiniGame|Input")
    TObjectPtr<UInputMappingContext> MiniGameContext;

    UPROPERTY(EditDefaultsOnly, Category = "MiniGame|Input")
    int32 MiniGameContextPriority = 50;

    UPROPERTY(EditDefaultsOnly, Category = "MiniGame|Input")
    bool bExclusiveContext = true;              //true면 미니게임 중 이동 등 다른 IMC가 꺼짐

    UPROPERTY(EditDefaultsOnly, Category = "MiniGame|UI")
    TSubclassOf<UUserWidget> HudWidgetClass;    //실행 중에만 화면에 띄움 (비워도 됨)

    UUserWidget* GetHudWidget() const { return HudWidget; }

private:
    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> HudWidget;

    FMPOnExecutionFinished FinishCallback;
    bool bIsRunning = false;
    bool bInputBound = false;

    void Cleanup();                             //입력 해제 + HUD 제거
};
