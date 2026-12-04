#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "MPSaveGame.generated.h"

//체크포인트 저장. 언어는 엔진이 GameUserSettings.ini에 따로 저장
UCLASS()
class KUMAMARU_API UMPSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame)
    int32 ChapterIndex = INDEX_NONE;    //MP GameFlowData의 챕터 순서

    UPROPERTY(SaveGame)
    FName StepID;                       //None이면 챕터 처음부터

    UPROPERTY(SaveGame)
    TSet<FName> Flags;                  //예전 KumaSaveGame::DialogueFlags 자리

    UPROPERTY(SaveGame)
    int32 ClearedChapterCount = 0;      //클리어한 챕터 수. 예전 세이브에는 없어서 0으로 읽힘

    UPROPERTY(SaveGame)
    double PlayTimeSeconds = 0.0;       //총 플레이 시간(초). 예전 세이브에는 없어서 0으로 읽힘
};
