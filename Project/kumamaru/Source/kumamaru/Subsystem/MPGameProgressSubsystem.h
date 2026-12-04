#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MPFlowTypes.h"
#include "MPGameProgressSubsystem.generated.h"

class UMPGameFlowData;
class UMPChapterData;

UCLASS()
class KUMAMARU_API UMPGameProgressSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Game Progress")
    void StartGame();                           //첫 챕터부터

    UFUNCTION(BlueprintCallable, Category = "Game Progress")
    void StartChapterAt(int32 Index);           //Index 챕터의 맵을 열고, 로드가 끝나면 챕터 시작

    UFUNCTION(BlueprintCallable, Category = "Game Progress")
    bool ContinueGame();                        //저장된 지점에서 이어하기. 저장이 없으면 false

    UFUNCTION(BlueprintPure, Category = "Game Progress")
    bool HasSaveGame() const;

    UFUNCTION(BlueprintCallable, Category = "Game Progress")
    bool DeleteSaveGame();                      //이어하기 지점, 해금 기록, 플래그 삭제. 실패하면 아무것도 안 지움

    int32 GetSavedChapterIndex() const;         //저장이 없거나 못 읽으면 INDEX_NONE

    bool IsChapterUnlocked(int32 Index);
    bool IsChapterCleared(int32 Index) const { return Index < ClearedChapterCount; }

    //해금 규칙: 데이터가 있고, 클리어한 챕터이거나 바로 다음 챕터
    static bool CanOpenChapter(int32 Index, int32 ClearedCount, int32 ChapterCount)
    {
        return Index >= 0 && Index < ChapterCount && Index <= ClearedCount;
    }

    double GetPlayTimeSeconds() const;          //저장된 시간 + 지금 챕터에서 흐른 시간
    static FString FormatPlayTime(double Seconds);      //시:분:초

    UFUNCTION(BlueprintCallable, Category = "Game Progress")
    void SetFlag(FName Flag) { Flags.Add(Flag); }      //다음 체크포인트 때 함께 저장

    UFUNCTION(BlueprintPure, Category = "Game Progress")
    bool HasFlag(FName Flag) const { return Flags.Contains(Flag); }

    UFUNCTION(BlueprintCallable, Category = "Game Progress")
    bool SetLanguage(const FString& Culture);   //"ko", "en". 패키징 빌드에서는 저장되고 다음 실행 때 엔진이 다시 적용

    UFUNCTION(BlueprintPure, Category = "Game Progress")
    int32 GetCurrentChapterIndex() const { return CurrentChapterIndex; }

private:
    UPROPERTY(Transient)
    TObjectPtr<const UMPGameFlowData> GameFlowData = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMPChapterData> CurrentChapterData = nullptr;    //실행 중 GC 방지

    int32 CurrentChapterIndex = INDEX_NONE;
    int32 PendingChapterIndex = INDEX_NONE;     //맵 로드가 끝나면 시작할 챕터
    FName PendingStartStepID;                   //맵 로드가 끝나면 이 스텝부터 시작
    FName CurrentStepID;                        //마지막으로 저장했거나 이어한 스텝
    TSet<FName> Flags;
    int32 ClearedChapterCount = 0;
    double PlayTimeSeconds = 0.0;
    double PlayStartTime = 0.0;                 //챕터가 진행 중일 때만 0이 아님
    bool bSaveUnreadable = false;               //깨진 세이브를 새 게임으로 덮어쓰지 않게 챕터 열기를 막음

    const UMPGameFlowData* LoadGameFlowData();
    bool OpenChapter(int32 Index, FName StartStepID);
    void SaveProgress(FName StepID);
    void StopPlayTime();                        //시간을 멈추고 세이브의 시간만 갱신
    void HandlePreLoadMap(const FString& MapName) { StopPlayTime(); }
    void HandlePostLoadMap(UWorld* LoadedWorld);
    void StartPendingChapter(TWeakObjectPtr<UWorld> WeakWorld, int32 Index, FName StartStepID);

    UFUNCTION()
    void HandleCheckpointReached(UMPChapterData* ChapterData, FName StepID);
    void HandleChapterFinished(EMPFinishResult Result, int32 Index);
};
