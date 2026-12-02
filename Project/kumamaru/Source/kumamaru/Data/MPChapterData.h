#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MPDialogueData.h"
#include "Subsystem/MPFlowTypes.h"
#include "MPChapterData.generated.h"

class ULevelSequence;
class AMPMiniGameBase;
class UMPScreenWidget;
class USoundBase;

UENUM(BlueprintType)
enum class EMPStepType : uint8
{
    DialogueBlock,
    Sequence,
    MiniGame,
    Screen          //챕터 제목, 끝 메뉴 등 전체 화면 위젯
};

USTRUCT(BlueprintType)
struct FMPStep
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName StepID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    EMPStepType StepType = EMPStepType::DialogueBlock;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StepType == EMPStepType::Sequence",
            EditConditionHides))
    TSoftObjectPtr<ULevelSequence> SequenceAsset;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StepType == EMPStepType::Sequence",
            EditConditionHides))
    bool bKeepFinalState = false;       //끝난 모습 유지 (시퀀스가 꺼낸 캐릭터 포함). 챕터가 끝날 때 정리

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StepType == EMPStepType::DialogueBlock",
            EditConditionHides))
    FName DialogueBlockID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StepType == EMPStepType::MiniGame",
            EditConditionHides))
    TSoftClassPtr<AMPMiniGameBase> MiniGameClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StepType == EMPStepType::Screen",
            EditConditionHides))
    TSoftClassPtr<UMPScreenWidget> ScreenClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    EMPStepAdvancePolicy AdvancePolicy = EMPStepAdvancePolicy::OnFinished;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "AdvancePolicy == EMPStepAdvancePolicy::OnSignal",
            EditConditionHides))
    FName AdvanceSignal;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    EMPStepStopCondition StopCondition = EMPStepStopCondition::RunToEnd;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StopCondition == EMPStepStopCondition::StopWhenStepFinishes",
            EditConditionHides))
    FName StopAtStepID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool bLoop = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool bIsCheckpoint = false;         //이 스텝이 시작될 때 자동 저장. 이어하기는 이 스텝부터 시작

};

UCLASS(BlueprintType)
class KUMAMARU_API UMPChapterData : public UDataAsset
{
    GENERATED_BODY()

public:
    const TArray<FMPStep>& GetSteps() const
    {
        return Steps;
    }

    const UMPDialogueData* GetDialogueData() const
    {
        return DialogueData;
    }

    const TSoftObjectPtr<USoundBase>& GetBackgroundSound() const
    {
        return BackgroundSound;
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    UPROPERTY(EditAnywhere, Category = "Chapter")
    TArray<FMPStep> Steps;

    UPROPERTY(EditAnywhere, Category = "Chapter")
    TObjectPtr<UMPDialogueData> DialogueData;

    UPROPERTY(EditAnywhere, Category = "Chapter")
    TSoftObjectPtr<USoundBase> BackgroundSound;     //챕터 동안 반복 재생 (비워도 됨)
};
 
