#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/MPChapterData.h"
#include "MPFlowTypes.h"
#include "MPChapterSubsystem.generated.h"

class UMPDialogueSubsystem;
class UAudioComponent;
class ALevelSequenceActor;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FMPOnChapterFinished,
    UMPChapterData*, ChapterData,
    EMPFinishResult, Result
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FMPOnCheckpointReached,
    UMPChapterData*, ChapterData,
    FName, StepID
);

struct FMPRunningStep
{
    int32 StepIndex = INDEX_NONE;
    FSimpleDelegate Stop;               //중간에 멈출 때 부름 (비어 있으면 멈출 것이 없는 스텝)
};

UCLASS()
class KUMAMARU_API UMPChapterSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Chapter")
    void StartChapter(UMPChapterData* ChapterData);                                     //블루프린트용 (콜백 없음)
    bool StartChapter(UMPChapterData* ChapterData, FMPOnExecutionFinished OnFinished, FName StartStepID = NAME_None);  //시작 못 하면 false (콜백 안 부름). StartStepID부터 (없으면 처음부터)

    UFUNCTION(BlueprintCallable, Category = "Chapter")
    void AbortChapter();                                                                //남은 스텝을 모두 멈추고 Skipped로 끝냄

    UFUNCTION(BlueprintCallable, Category = "Chapter")
    void SendSignal(FName Signal);                                                      //대사 WaitForEvent 줄과 OnSignal 스텝에 전달

    UFUNCTION(BlueprintCallable, Category = "Chapter")
    void StopBackgroundSound();                 //미니게임 클리어 등 챕터 중간에 끌 때도 사용

    UFUNCTION(BlueprintPure, Category = "Chapter")
    bool IsChapterRunning() const { return CurrentChapterData != nullptr; }

    UPROPERTY(BlueprintAssignable, Category = "Chapter")
    FMPOnChapterFinished OnChapterFinished;     //UI 표시용 (흐름 제어는 StartChapter의 OnFinished)

    UPROPERTY(BlueprintAssignable, Category = "Chapter")
    FMPOnCheckpointReached OnCheckpointReached; //체크포인트 스텝 시작 (저장은 진행 서브시스템이 함)

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMPChapterData> CurrentChapterData = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMPDialogueSubsystem> DialogueSubsystem = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> BackgroundAudio;

    UPROPERTY(Transient)
    TArray<TObjectPtr<ALevelSequenceActor>> KeptSequenceActors;

    void StartBackgroundSound(USoundBase* Sound);

    UFUNCTION()
    void HandleBackgroundSoundFinished();

    TArray<FMPRunningStep> RunningSteps;       //지금 실행 중인 스텝들 (뒤에서 도는 스텝 포함)
    int32 FlowIndex = INDEX_NONE;               //흐름이 지금 기다리는 스텝. Steps.Num()이면 마지막 스텝을 지남
    uint32 ChapterRunSerial = 0;                //스텝 시작 도중 챕터가 끝나고 다시 시작됐는지 구분
    FMPOnExecutionFinished ChapterFinishedCallback;

    void StartStep(int32 StepIndex);
    void AdvanceFrom(int32 StepIndex);          //StepIndex가 흐름 위치일 때만 다음 스텝으로
    void StopStepsWaitingFor(FName FinishedStepID);
    void TryFinishChapter();
    void FinishChapter(EMPFinishResult Result);

    void HandleStepFinished(EMPFinishResult Result, int32 StepIndex);   //모든 스텝 타입의 완료 보고를 받는 곳
};
