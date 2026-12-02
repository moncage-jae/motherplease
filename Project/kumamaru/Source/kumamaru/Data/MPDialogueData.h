#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MPDialogueData.generated.h"

class USoundBase;
class UStringTable;

UENUM(BlueprintType)
enum class EMPDialogueAdvanceMode : uint8                              //다음대사 진행방식
{
    WaitForInput UMETA(DisplayName = "Wait For Input"),                //플레이어 입력 시 넘김
    Auto         UMETA(DisplayName = "Auto (Delay Time)"),             //Delay Time 만큼 대기 후 넘김
    WaitForEvent UMETA(DisplayName = "Wait For Event")                 //EventSignal 신호가 오면 넘김
};

USTRUCT(BlueprintType)
struct FMPDialogueLine      //화면에 한번 표시할 대사 한 줄
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName LineID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName SpeakerID;                    //MP Game 설정의 SpeakerData 키. None이면 이름 없음 (내레이션)

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText DialogueText;                 //String Table 항목을 가리켜야 함

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    EMPDialogueAdvanceMode AdvanceMode = EMPDialogueAdvanceMode::WaitForInput;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "AdvanceMode == EMPDialogueAdvanceMode::Auto",
            EditConditionHides, ClampMin = "0.1", Units = "s"))
    float DelaySeconds = 0.1f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        meta = (EditCondition = "AdvanceMode == EMPDialogueAdvanceMode::WaitForEvent",
            EditConditionHides))
    FName EventSignal;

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

    UFUNCTION(CallInEditor, Category = "Import")
    void RebuildFromSourceTable();          //SourceTable의 메타데이터로 Blocks를 통째로 다시 만듦
#endif

private:
    UPROPERTY(EditAnywhere, Category = "Dialogue")
    TMap<FName, FMPDialogueBlock> Blocks;

#if WITH_EDITORONLY_DATA
    UPROPERTY(EditAnywhere, Category = "Import")
    TObjectPtr<UStringTable> SourceTable;   //대사 CSV를 Import한 String Table
#endif

};
