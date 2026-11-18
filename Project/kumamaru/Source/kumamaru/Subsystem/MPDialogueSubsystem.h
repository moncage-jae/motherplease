#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../Data/MPDialogueData.h"
#include "MPFlowTypes.h"
#include "TimerManager.h"
#include "MPDialogueSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FMPOnLineStarted,
    FText, SpeakerName,
    FText, DialogueText,
    int32, LineIndex
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FMPOnBlockFinished,
    FName, BlockID,
    EMPFinishResult, Result
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FMPOnRevealAllRequested,
    int32, LineIndex
);

class UMPInputContextSubsystem;

UCLASS()
class KUMAMARU_API UMPDialogueSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    void SetDialogueData(const UMPDialogueData* NewData);       //현재 챕터의 대사 데이터 등록
    bool PlayDialogueBlock(FName BlockID, FMPOnExecutionFinished OnFinished = FMPOnExecutionFinished());
    bool IsDialoguePlaying() const { return bIsPlaying; }

    void AdvanceDialogue();                                     //입력에 의한 진행 (넘기기 규칙은 여기에만)
    void RequestRevealAll();                                    //현재 줄 전체 표시 요청 (모드 무관)

    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FMPOnLineStarted OnLineStarted;

    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FMPOnRevealAllRequested OnRevealAllRequested;               //UI 표시용 (타이핑 즉시 완료)

    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FMPOnBlockFinished OnBlockFinished;                         //UI 표시용 (흐름 제어는 PendingFinishCallback)

    UFUNCTION()
    void NotifyLineDisplayed(int32 LineIndex);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

    UPROPERTY(Transient)
    TObjectPtr<const UMPDialogueData> DialogueData = nullptr;

    FMPOnExecutionFinished PendingFinishCallback;               //요청자에게만 보낼 완료 콜백

    UPROPERTY(Transient)
    TObjectPtr<UMPInputContextSubsystem> InputContextSubsystem = nullptr;

    void PushDialogueContext();

    const FMPDialogueLine* GetCurrentLine() const;
    void StartCurrentLine();


    FName CurrentBlockID = NAME_None;
    int32 CurrentLineIndex = 0;
    bool bIsPlaying = false;
    bool bLineDisplayed = false;
    FTimerHandle AutoAdvanceTimerHandle;

    void GoToNextLine();
    void FinishBlock(EMPFinishResult Result);
    void ResetPlaybackState();
};
