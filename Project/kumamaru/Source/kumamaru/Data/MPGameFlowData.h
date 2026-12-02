#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MPGameFlowData.generated.h"

class UMPChapterData;

USTRUCT(BlueprintType)
struct FMPGameFlowEntry      //챕터 하나 = 챕터 데이터 + 그 챕터를 실행할 맵
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UMPChapterData> Chapter;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UWorld> Map;
};

UCLASS(BlueprintType)
class KUMAMARU_API UMPGameFlowData : public UDataAsset
{
    GENERATED_BODY()

public:
    const TArray<FMPGameFlowEntry>& GetChapters() const
    {
        return Chapters;
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    UPROPERTY(EditAnywhere, Category = "Game Flow")
    TArray<FMPGameFlowEntry> Chapters;      //재생 순서대로
};
