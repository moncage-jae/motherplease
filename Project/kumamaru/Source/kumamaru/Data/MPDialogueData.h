#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MPDialogueData.generated.h"

class USoundBase;

UENUM(BlueprintType)
enum class EMPDialogueAdvanceMode : uint8                              //다음대사 진행방식
{
    WaitForInput UMETA(DisplayName = "Wait For Input"),                //플레이어 입력 시 넘김
    Auto         UMETA(DisplayName = "Auto (Delay Time)"),             //Delay Time 만큼 대기 후 넘김
    WaitForEvent UMETA(DisplayName = "Wait For Event", Hidden)         //이벤트 종료 후 넘김 (해제 API 구현 전까지 숨김)
};

USTRUCT(BlueprintType)
struct FMPDialogueLine      //화면에 한번 표시할 대사 한 줄
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName LineID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText SpeakerName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText DialogueText;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    EMPDialogueAdvanceMode AdvanceMode = EMPDialogueAdvanceMode::WaitForInput;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "AdvanceMode == EMPDialogueAdvanceMode::Auto",
            EditConditionHides, ClampMin = "0.1", Units = "s"))
    float DelaySeconds = 0.1f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundBase> VoiceAudio;
};

USTRUCT(BlueprintType)
struct FMPDialogueBlock     //연속해서 재생할 대사 묶음
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FMPDialogueLine> Lines;
};

UCLASS(BlueprintType)
class KUMAMARU_API UMPDialogueData : public UDataAsset
{
    GENERATED_BODY()

public:
    const FMPDialogueBlock* FindBlock(FName BlockID) const
    {
        return Blocks.Find(BlockID);
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    UPROPERTY(EditAnywhere, Category = "Dialogue")
    TMap<FName, FMPDialogueBlock> Blocks;

};
