#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/MPDialogueData.h"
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
class UMPSpeakerData;
class UAudioComponent;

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

    //위젯이 생성 시점에 현재 줄을 가져갈 때 사용. 재생 중이 아니면 false
    bool GetCurrentLineView(FText& OutSpeaker, FText& OutText, int32& OutLineIndex, bool& bOutDisplayed);

    void ReceiveSignal(FName Signal);                           //WaitForEvent 줄의 EventSignal과 같으면 다음 줄로
    void StopDialogue();                                       //재생 중인 블록을 Skipped로 끝냄 (완료 콜백도 불림)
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

    UPROPERTY(Transient)
    TObjectPtr<const UMPSpeakerData> SpeakerData = nullptr;

    FText GetSpeakerDisplayName(FName SpeakerID);

    FMPOnExecutionFinished PendingFinishCallback;              //요청자에게만 보낼 완료 콜백

    UPROPERTY(Transient)
    TObjectPtr<UMPInputContextSubsystem> InputContextSubsystem = nullptr;

    void PushDialogueContext();

    const FMPDialogueLine* GetCurrentLine() const;
    void StartCurrentLine();


    FName CurrentBlockID = NAME_None;
    int32 CurrentLineIndex = 0;
    bool bIsPlaying = false;
    bool bLineDisplayed = false;
    bool bEventSignalReceived = false;                          //타이핑 중에 신호가 먼저 온 경우
    FTimerHandle AutoAdvanceTimerHandle;

    void GoToNextLine();
    void FinishBlock(EMPFinishResult Result);
    void ResetPlaybackState();

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> VoiceAudio;

    void StopVoice();
    void EnsureDialogueWidget();        //듣는 위젯이 없으면 설정의 대사창을 만들어 띄움
};
