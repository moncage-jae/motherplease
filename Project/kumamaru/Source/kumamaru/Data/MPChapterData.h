#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MPDialogueData.h"
#include "MPChapterData.generated.h"

class ULevelSequence;

UENUM(BlueprintType)
enum class EMPStepType : uint8
{
    DialogueBlock,
    Sequence,
    MiniGame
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
        meta = (EditCondition = "StepType == EMPStepType::DialogueBlock",
            EditConditionHides))
    FName DialogueBlockID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "StepType == EMPStepType::MiniGame",
            EditConditionHides))
    FName MiniGameID;
    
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

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    UPROPERTY(EditAnywhere, Category = "Chapter")
    TArray<FMPStep> Steps;

    UPROPERTY(EditAnywhere, Category = "Chapter")
    TObjectPtr<UMPDialogueData> DialogueData;
};
 
