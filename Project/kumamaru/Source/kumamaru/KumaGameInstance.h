// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "KumaGameInstance.generated.h"

class UKumaSaveGame;
class AKumaChapterOneDirector;
class AKumaChapterTwoDirector;
class UAudioComponent;
class USoundBase;
class UWorld;

UCLASS(Config = Game)
class KUMAMARU_API UKumaGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	bool SaveKumaGame();
	  
	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	bool LoadKumaGame();

	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	bool SaveKumaGameToSlot(const FString& SlotName, int32 UserIndex);

	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	bool LoadKumaGameFromSlot(const FString& SlotName, int32 UserIndex);

	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	bool DoesKumaSaveExist() const;

	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	bool DoesKumaSaveExistInSlot(const FString& SlotName, int32 UserIndex) const;

	UFUNCTION(BlueprintCallable, Category = "Kuma Save")
	UKumaSaveGame* GetCurrentKumaSave() const;

	UFUNCTION(BlueprintCallable, Category = "Kuma Chapter")
	void OpenChapterTwo();

	/** Starts the looping ambience for either playable chapter. */
	void StartChapterAmbience(UWorld* World);

	/** Stops the chapter ambience when that chapter's mini-game is cleared. */
	void StopChapterAmbience();

protected:
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Kuma Chapter 1")
	bool bAutoStartChapterOne = true;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Kuma Chapter 1")
	FName ChapterOneLevelName = FName(TEXT("MP_Room_WIP_V04_JM"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kuma Save")
	FString DefaultSaveSlotName = TEXT("KumaSlot_0");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kuma Save")
	int32 DefaultUserIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Kuma Save")
	TObjectPtr<UKumaSaveGame> CurrentKumaSave;

private:
	bool bApplyKumaSaveAfterMapLoad = false;
	bool bStartChapterTwoAfterMapLoad = false;

	UPROPERTY(Transient)
	TObjectPtr<AKumaChapterOneDirector> ChapterOneDirector;

	UPROPERTY(Transient)
	TObjectPtr<AKumaChapterTwoDirector> ChapterTwoDirector;

	UPROPERTY(EditDefaultsOnly, Category = "Kuma Audio")
	TSoftObjectPtr<USoundBase> ChapterAmbienceSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/ambience.ambience")));

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChapterAmbienceAudioComponent;

	bool bChapterAmbienceShouldLoop = false;

	UFUNCTION()
	void HandleChapterAmbienceFinished();

	UPROPERTY(Config, EditAnywhere, Category = "Kuma Start Scene|Audio")
	FName StartSceneLevelName = FName(TEXT("StartScene"));

	UPROPERTY(EditDefaultsOnly, Category = "Kuma Start Scene|Audio")
	TSoftObjectPtr<USoundBase> StartSceneBgmSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/MP_themesong.MP_themesong")));

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StartSceneBgmAudioComponent;

	bool bStartSceneBgmShouldLoop = false;

	UFUNCTION()
	void HandleStartSceneBgmFinished();

	void CaptureWorldState(UKumaSaveGame* SaveGameObject) const;
	bool ApplyWorldState(const UKumaSaveGame* SaveGameObject) const;
	void HandlePreLoadMap(const FString& MapName);
	void HandlePostLoadMapWithWorld(UWorld* LoadedWorld);
	void UpdateStartSceneBgmForWorld(UWorld* LoadedWorld);
	void StartStartSceneBgm(UWorld* World);
	void StopStartSceneBgm();
	void ApplyPendingWorldState();
	void TryStartChapterOne(UWorld* LoadedWorld);
	void SpawnChapterOneDirector(UWorld* LoadedWorld);
	void ShowChapterTwoIntro(UWorld* LoadedWorld);
};
