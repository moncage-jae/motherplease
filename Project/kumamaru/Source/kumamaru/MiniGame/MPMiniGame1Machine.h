#pragma once

#include "CoreMinimal.h"
#include "MPMiniGameBase.h"
#include "MPMiniGame1Machine.generated.h"

class UInputAction;
class ULevelSequence;
class ALevelSequenceActor;
class USoundBase;
class UAudioComponent;
class UCameraShakeBase;
class UArmControlComponent;
class UMPMiniGame1Widget;

UENUM()
enum class EMPMiniGame1Phase : uint8
{
    None,
    FirstPrompt, FirstDirection, FirstDialogue,
    SecondPrompt, SecondDirection, SecondDialogue,
    ButtonPrompt, Countdown,
    Failure, Success
};

//방향키로 팔을 두 번 움직인 뒤, 제한 시간 안에 손을 버튼에 대고 E. 시간이 다 되면 실패 대사 후 처음부터 다시
UCLASS(Blueprintable)
class KUMAMARU_API AMPMiniGame1Machine : public AMPMiniGameBase
{
    GENERATED_BODY()

public:
    AMPMiniGame1Machine();
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void HandleMiniGameStarted() override;
    virtual void HandleMiniGameFinished(EMPFinishResult Result) override;
    virtual void SetupMiniGameInput(UEnhancedInputComponent* EnhancedInput) override;

    UPROPERTY(EditDefaultsOnly, Category = "MiniGame1|Input")
    TObjectPtr<UInputAction> DirectionAction;       //MiniGameContext 안의 방향키 액션

    UPROPERTY(EditDefaultsOnly, Category = "MiniGame1|Input")
    TObjectPtr<UInputAction> InteractAction;        //MiniGameContext 안의 E 액션

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Text")
    FText MoveInstruction;                          //String Table: "움직이세요 (방향키를 조작하세요)"

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Text")
    FText ButtonInstruction;                        //String Table: "버튼을 눌러 기계의 작동을 멈추세요 (E 키로 상호작용)"

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Dialogue")
    FName FirstMoveBlockID;

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Dialogue")
    FName SecondMoveBlockID;

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Dialogue")
    FName FailureBlockID;

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Dialogue")
    FName EndSequenceBlockID;                       //성공 후 시퀀스와 동시에 나오는 대사

    UPROPERTY(EditAnywhere, Category = "MiniGame1")
    TSoftObjectPtr<ULevelSequence> EndSequence;

    UPROPERTY(EditAnywhere, Category = "MiniGame1")
    TSoftObjectPtr<USoundBase> LoopSound;           //미니게임 동안 반복 재생

    UPROPERTY(EditAnywhere, Category = "MiniGame1")
    TSubclassOf<UCameraShakeBase> FirstMoveShake;

    UPROPERTY(EditAnywhere, Category = "MiniGame1")
    FName ButtonMeshName = TEXT("SM_IR_RMC_Button");    //버튼 액터의 StaticMesh 에셋 이름 (액터 이름과 다름)

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Tuning", meta = (ClampMin = "0.0", Units = "cm"))
    float ButtonReachDistance = 5.f;

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Tuning", meta = (ClampMin = "1.0", Units = "s"))
    float CountdownSeconds = 60.f;

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Tuning", meta = (ClampMin = "0.1", Units = "s"))
    float InstructionSeconds = 2.5f;                //표시 2초 + 사라짐 0.5초

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Tuning", meta = (ClampMin = "0.01", Units = "s"))
    float RestartDelaySeconds = 0.85f;              //0이면 SetTimer가 타이머를 지워 재시작이 안 되므로 최소값

    UPROPERTY(EditAnywhere, Category = "MiniGame1|Tuning", meta = (ClampMin = "0.01", Units = "s"))
    float EndFadeSeconds = 0.75f;

private:
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> LoopAudio;

    UPROPERTY(Transient)
    TObjectPtr<ALevelSequenceActor> EndSequenceActor;

    EMPMiniGame1Phase Phase = EMPMiniGame1Phase::None;
    float RemainingSeconds = 0.f;
    bool bPlayingDialogue = false;
    bool bSavedLookIgnored = false;
    bool bEndSequenceFinished = false;
    bool bEndDialogueFinished = false;
    FTimerHandle PhaseTimer;

    void BeginRound();
    void ShowPrompt(EMPMiniGame1Phase PromptPhase, const FText& Instruction);
    void HandlePromptFinished();
    void HandleDirection();
    void HandleInteract();
    void StartFailure();
    void StartSuccess();
    void TryFinishSuccess();
    void PlayBlock(FName BlockID, TFunction<void()> Then);     //실패해도 Then을 불러 멈추지 않게
    void LockArmNextTick();
    void StartLoopSound();
    void StopLoopSound();

    UFUNCTION()
    void HandleLoopSoundFinished();

    UArmControlComponent* FindArmControl() const;
    void SetArmInputEnabled(bool bEnabled) const;
    bool IsHandAtButton() const;
    UMPMiniGame1Widget* GetWidget() const;
};
