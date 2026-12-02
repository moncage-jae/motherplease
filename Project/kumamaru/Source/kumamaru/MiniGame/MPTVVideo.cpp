#include "MPTVVideo.h"
#include "MediaPlayer.h"
#include "FileMediaSource.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPTVVideo, Log, All);

void AMPTVVideo::HandleMiniGameStarted()
{
	GetWorldTimerManager().SetTimer(StartTimer, this, &AMPTVVideo::StartVideo, StartDelay, false);
}

void AMPTVVideo::StartVideo()
{
	UMediaPlayer* Player = MediaPlayer.LoadSynchronous();
	UMaterialInterface* Material = VideoMaterial.LoadSynchronous();
	const FString FilePath = FPaths::Combine(FPaths::ProjectContentDir(), VideoFile);

	for (TActorIterator<AActor> It(GetWorld()); It && !ScreenMesh; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == ScreenMeshName && Mesh->GetNumMaterials() > 0)
			{
				ScreenMesh = Mesh;
				break;
			}
		}
	}

	if (!Player || !Material || !ScreenMesh || !IFileManager::Get().FileExists(*FilePath))
	{
		UE_LOG(LogMPTVVideo, Error, TEXT("TV 영상 준비 실패 - Player: %s, Material: %s, Screen: %s, File: %s"),
			*GetNameSafe(Player), *GetNameSafe(Material), *GetNameSafe(ScreenMesh), *FilePath);
		ScreenMesh = nullptr;
		FinishMiniGame(EMPFinishResult::Skipped);		//영상은 연출이라 챕터는 계속 진행
		return;
	}

	UFileMediaSource* Source = NewObject<UFileMediaSource>(this);
	Source->SetFilePath(FilePath);

	OriginalMaterial = ScreenMesh->GetMaterial(0);
	ScreenMesh->SetMaterial(0, Material);

	ActivePlayer = Player;
	ActivePlayer->OnEndReached.AddDynamic(this, &AMPTVVideo::HandleVideoEnded);
	ActivePlayer->OnMediaOpenFailed.AddDynamic(this, &AMPTVVideo::HandleOpenFailed);
	ActivePlayer->PlayOnOpen = true;				//열리면 바로 재생 (예전 OnMediaOpened → Play 대신)
	ActivePlayer->SetLooping(false);

	if (!ActivePlayer->OpenSource(Source))
	{
		HandleOpenFailed(FilePath);
	}
}

void AMPTVVideo::HandleVideoEnded()
{
	FinishMiniGame(EMPFinishResult::Completed);
}

void AMPTVVideo::HandleOpenFailed(FString FailedUrl)
{
	UE_LOG(LogMPTVVideo, Error, TEXT("TV 영상 열기 실패: %s"), *FailedUrl);
	FinishMiniGame(EMPFinishResult::Skipped);
}

void AMPTVVideo::HandleMiniGameFinished(EMPFinishResult Result)
{
	StopVideo();
}

void AMPTVVideo::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVideo();		//맵 전환 등으로 끝날 때도 MediaPlayer 에셋이 계속 재생되지 않게
	Super::EndPlay(EndPlayReason);
}

void AMPTVVideo::StopVideo()
{
	GetWorldTimerManager().ClearTimer(StartTimer);

	if (ActivePlayer)
	{
		ActivePlayer->OnEndReached.RemoveDynamic(this, &AMPTVVideo::HandleVideoEnded);
		ActivePlayer->OnMediaOpenFailed.RemoveDynamic(this, &AMPTVVideo::HandleOpenFailed);
		ActivePlayer->Close();
		ActivePlayer = nullptr;
	}

	if (ScreenMesh)
	{
		ScreenMesh->SetMaterial(0, OriginalMaterial);
		ScreenMesh = nullptr;
		OriginalMaterial = nullptr;
	}
}
