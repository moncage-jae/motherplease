#pragma once

#include "CoreMinimal.h"
#include "MPMiniGameBase.h"
#include "MPMiniGame0Butterfly.generated.h"

class ULevelSequence;
class ALevelSequenceActor;
class UMPEyeDragWidget;

USTRUCT(BlueprintType)
struct FMPButterflyMove
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<ULevelSequence> Sequence;        //나비가 날아가는 시퀀스 (끝 프레임에서 멈춤)

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName FoundDialogueBlockID;                     //찾았을 때 재생할 대사 (챕터 DialogueData). None이면 바로 다음
};

//나비가 날아간 뒤 화면 중앙(조준점)에 나비를 맞추면 다음 이동. 마지막 이동까지 찾으면 Completed
UCLASS(Blueprintable)
class KUMAMARU_API AMPMiniGame0Butterfly : public AMPMiniGameBase
{
    GENERATED_BODY()

public:
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void HandleMiniGameStarted() override;
    virtual void HandleMiniGameFinished(EMPFinishResult Result) override;

    UPROPERTY(EditAnywhere, Category = "MiniGame0")
    TArray<FMPButterflyMove> Moves;

    UPROPERTY(EditAnywhere, Category = "MiniGame0", meta = (ClampMin = "0.1", Units = "cm"))
    float ReticleTolerance = 7.5f;

    UPROPERTY(EditAnywhere, Category = "MiniGame0|Look", meta = (ClampMin = "0.0", Units = "deg"))
    float LookSpeed = 60.f;     //초당 회전 각도. 많이 끌어도 일정 [TBD]

    UPROPERTY(EditAnywhere, Category = "MiniGame0|Look", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
    float MaxYaw = 90.f;        //시작 방향 기준 좌우 한계

    UPROPERTY(EditAnywhere, Category = "MiniGame0|Look", meta = (ClampMin = "0.0", ClampMax = "89.0", Units = "deg"))
    float MaxPitch = 45.f;      //시작 방향 기준 상하 한계

private:
    UPROPERTY(Transient)
    TObjectPtr<ALevelSequenceActor> ButterflySequenceActor;

    UPROPERTY(Transient)
    TObjectPtr<UMPEyeDragWidget> EyeWidget;     //HudWidgetClass가 UMPEyeDragWidget 자식이어야 조작 가능

    FRotator BaseRotation = FRotator::ZeroRotator;  //기준 0°: 미니게임 시작 때 보던 방향
    int32 MoveIndex = INDEX_NONE;
    bool bSearching = false;
    bool bPlayingFoundDialogue = false;
    bool bSavedLookIgnored = false;

    void PlayMove(int32 Index);
    void BeginSearch();
    void HandleButterflyFound();
    void GoToNextMove();
    void StopButterflySequence();
    void BeginLookMode();
    void ApplyEyeDrag(float DeltaSeconds) const;
    void SetArmInputEnabled(bool bEnabled) const;
    bool IsButterflyActor(const AActor* Actor) const;
    bool IsButterflyAtReticle() const;
};
