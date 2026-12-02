#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MPSpeakerData.generated.h"

UCLASS(BlueprintType)
class KUMAMARU_API UMPSpeakerData : public UDataAsset
{
    GENERATED_BODY()

public:
    const FText* FindDisplayName(FName SpeakerID) const
    {
        return Speakers.Find(SpeakerID);
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    UPROPERTY(EditAnywhere, Category = "Speaker")
    TMap<FName, FText> Speakers;        //SpeakerID → 표시 이름 (ST_Speakers 항목)
};
