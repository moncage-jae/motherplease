// Fill out your copyright notice in the Description page of Project Settings.

#include "KumaChapterOneDirector.h"

#include "ArmControlComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "KumaChapterIntroWidget.h"
#include "KumaDialogueBoxWidget.h"
#include "KumaMiniGame0Widget.h"
#include "KumaChapterEndWidget.h"
#include "KumaGameInstance.h"
#include "AMPPlayerCharacter.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MediaPlayer.h"
#include "FileMediaSource.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogKumaChapterOne, Log, All);

namespace KumaChapterOne
{
	const FName RoomNarration(TEXT("CH01_ROOM_NARRATION"));
	const FName HankCall(TEXT("CH01_HANK_CALL"));
	const FName MotherEnter(TEXT("CH01_MOTHER_ENTER"));
	const FName MotherConversation(TEXT("CH01_MOTHER_CONVERSATION"));
	const FName MotherExit(TEXT("CH01_MOTHER_EXIT"));
	const FName MiniGameFirstFound(TEXT("MG0_FIRST_FOUND"));
	const FName MiniGameSecondFound(TEXT("MG0_SECOND_FOUND"));
	const FName MiniGameTVReaction(TEXT("MG0_TV_REACTION"));
	const FName MiniGameEnd(TEXT("MG0_END"));

	const FName Tomas(TEXT("tomas"));
	const FName Hank(TEXT("hank"));
	const FName Annie(TEXT("annie"));
	constexpr float ButterflyReticleTolerance = 7.5f;
}

AKumaChapterOneDirector::AKumaChapterOneDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	HankSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/videotape_sequence1.videotape_sequence1")));
	MotherEnterSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Characters/Mother_ANI/Comein1.Comein1")));
	MotherExitSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Characters/Mother_ANI/goout1.goout1")));
	TVMediaPlayerAsset = TSoftObjectPtr<UMediaPlayer>(FSoftObjectPath(TEXT("/Game/Test/video_test/NewMediaPlayer.NewMediaPlayer")));
	TVMediaSourceAsset = TSoftObjectPtr<UFileMediaSource>(FSoftObjectPath(TEXT("/Game/Test/video_test/vid1.vid1")));
	TVVideoMaterialAsset = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Test/video_test/NewMediaPlayer_Video_Mat.NewMediaPlayer_Video_Mat")));
	BirdSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/bird.bird")));
	ButterflySequences[0] = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/Butter_Fly_Sequence/ButterFly.ButterFly")));
	ButterflySequences[1] = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/Butter_Fly_Sequence/ButterFly1.ButterFly1")));
	ButterflySequences[2] = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/Butter_Fly_Sequence/ButterFly2.ButterFly2")));
	TVSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/Dummy_sequence.Dummy_sequence")));
}

void AKumaChapterOneDirector::BeginPlay()
{
	Super::BeginPlay();

	if (UKumaDialogueSubsystem* DialogueSubsystem = GetDialogueSubsystem())
	{
		DialogueSubsystem->OnDialogueSequenceFinished.AddDynamic(this, &AKumaChapterOneDirector::HandleDialogueSequenceFinished);
	}

	GetWorldTimerManager().SetTimerForNextTick(this, &AKumaChapterOneDirector::StartChapterOne);
}

void AKumaChapterOneDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(MotherEnterDialogueTimerHandle);
	GetWorldTimerManager().ClearTimer(TVVideoStartTimer);

	if (UKumaDialogueSubsystem* DialogueSubsystem = GetDialogueSubsystem())
	{
		DialogueSubsystem->OnDialogueSequenceFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleDialogueSequenceFinished);
	}

	if (HankSequencePlayer)
	{
		HankSequencePlayer->Stop();
	}
	if (ActiveTVMediaPlayer)
	{
		ActiveTVMediaPlayer->OnMediaOpened.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVMediaOpened);
		ActiveTVMediaPlayer->OnMediaOpenFailed.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVMediaOpenFailed);
		ActiveTVMediaPlayer->OnEndReached.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVVideoEnded);
		ActiveTVMediaPlayer->Close();
	}
	RestoreTVOriginalMaterial();

	if (MotherEnterSequencePlayer)
	{
		MotherEnterSequencePlayer->OnFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleMotherEnterSequenceFinished);
		MotherEnterSequencePlayer->Stop();
	}

	if (MotherExitSequencePlayer)
	{
		MotherExitSequencePlayer->OnFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleMotherExitSequenceFinished);
		MotherExitSequencePlayer->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

void AKumaChapterOneDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bMiniGame0Searching) return;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC) return;

	FVector CameraLocation;
	FRotator CameraRotation;
	PC->GetPlayerViewPoint(CameraLocation, CameraRotation);
	FVector CameraForward = CameraRotation.Vector();

	// This is a geometry test, not a collision trace: the reticle is the exact
	// centre ray of the camera, and the target is the butterfly bounds centre.
	for (TActorIterator<AActor> ActorIt(GetWorld()); ActorIt; ++ActorIt)
	{
		AActor* ButterflyActor = *ActorIt;
		if (!IsButterflyHit(ButterflyActor)) continue;

		const FVector ButterflyCenter = ButterflyActor->GetComponentsBoundingBox(true).GetCenter();
		const FVector ToButterfly = ButterflyCenter - CameraLocation;
		const float TargetDepth = FVector::DotProduct(ToButterfly, CameraForward);
		if (TargetDepth <= 0.f) continue;

		const FVector ReticlePointAtTargetDepth = CameraLocation + CameraForward * TargetDepth;
		const float DistanceFromReticleCenter = FVector::Dist(ButterflyCenter, ReticlePointAtTargetDepth);
		if (DistanceFromReticleCenter <= KumaChapterOne::ButterflyReticleTolerance)
		{
			UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] Butterfly aligned. Move=%d Distance=%.2f Tolerance=%.2f"), ButterflyMoveIndex + 1, DistanceFromReticleCenter, KumaChapterOne::ButterflyReticleTolerance);
			HandleButterflyFound();
			return;
		}
	}
}

void AKumaChapterOneDirector::StartChapterOne()
{
	if (bHasStarted)
	{
		return;
	}

	bHasStarted = true;
	SetPlayerArmInputEnabled(false);
	CreateDialogueWidget();
	CreateChapterIntroWidget();
}

void AKumaChapterOneDirector::StartRoomNarration()
{
	if (USoundBase* Bird = BirdSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Bird);
	}
	PlayDialogue(KumaChapterOne::RoomNarration, BuildRoomNarration());
}

void AKumaChapterOneDirector::ScheduleTVVideoAfterFinalButterfly()
{
	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(TVVideoStartTimer);
	GetWorldTimerManager().SetTimer(TVVideoStartTimer, this, &AKumaChapterOneDirector::StartTVVideoPlayback, 1.f, false);
	UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] Final butterfly found. TV video will start in 1.0 seconds."));
}

void AKumaChapterOneDirector::StartTVVideoPlayback()
{
	UMediaPlayer* MediaPlayer = TVMediaPlayerAsset.LoadSynchronous();
	UFileMediaSource* MediaSource = TVMediaSourceAsset.LoadSynchronous();
	UMaterialInterface* VideoMaterial = TVVideoMaterialAsset.LoadSynchronous();
	if (!MediaPlayer || !MediaSource || !VideoMaterial)
	{
		UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] TV video assets could not be loaded. Player=%s Source=%s Material=%s"), *GetNameSafe(MediaPlayer), *GetNameSafe(MediaSource), *GetNameSafe(VideoMaterial));
		return;
	}

	// FileMediaSource stores an editor-machine absolute path. Override it with the
	// packaged Movies location so the same source works in an installed build.
	const FString PackagedVideoPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Movies/mp_cave.mp4"));
	if (!IFileManager::Get().FileExists(*PackagedVideoPath))
	{
		UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] Packaged TV video is missing: %s"), *PackagedVideoPath);
		RestoreTVOriginalMaterial();
		return;
	}
	MediaSource->SetFilePath(PackagedVideoPath);

	UStaticMeshComponent* TVMesh = nullptr;
	for (TActorIterator<AActor> ActorIt(GetWorld()); ActorIt; ++ActorIt)
	{
		AActor* Actor = *ActorIt;
		if (!Actor)
		{
			continue;
		}

		TInlineComponentArray<UStaticMeshComponent*> StaticMeshComponents(Actor);
		for (UStaticMeshComponent* CandidateMesh : StaticMeshComponents)
		{
			const UStaticMesh* StaticMesh = CandidateMesh ? CandidateMesh->GetStaticMesh() : nullptr;
			const bool bIsTVScreenMesh = StaticMesh && StaticMesh->GetName().Equals(TEXT("SM_TVStand_Glass"), ESearchCase::IgnoreCase);
			if (bIsTVScreenMesh)
			{
				TVMesh = CandidateMesh;
				break;
			}
		}

		if (TVMesh)
		{
			break;
		}
	}
	if (!TVMesh || TVMesh->GetNumMaterials() == 0)
	{
		UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] TV screen mesh 'SM_TVStand_Glass' or its material slot was not found."));
		return;
	}

	ActiveTVMesh = TVMesh;
	OriginalTVMaterial = ActiveTVMesh->GetMaterial(0);
	ActiveTVMesh->SetMaterial(0, VideoMaterial);
	ActiveTVMediaPlayer = MediaPlayer;
	ActiveTVMediaPlayer->OnMediaOpened.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVMediaOpened);
	ActiveTVMediaPlayer->OnMediaOpenFailed.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVMediaOpenFailed);
	ActiveTVMediaPlayer->OnEndReached.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVVideoEnded);
	ActiveTVMediaPlayer->OnMediaOpened.AddDynamic(this, &AKumaChapterOneDirector::HandleTVMediaOpened);
	ActiveTVMediaPlayer->OnMediaOpenFailed.AddDynamic(this, &AKumaChapterOneDirector::HandleTVMediaOpenFailed);
	ActiveTVMediaPlayer->OnEndReached.AddDynamic(this, &AKumaChapterOneDirector::HandleTVVideoEnded);
	ActiveTVMediaPlayer->SetLooping(false);
	ActiveTVMediaPlayer->Close();
	const bool bOpenRequested = ActiveTVMediaPlayer->OpenSource(MediaSource);
	if (!bOpenRequested)
	{
		UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] TV video could not be opened immediately. Restoring the original material. File=%s"), *PackagedVideoPath);
		RestoreTVOriginalMaterial();
		return;
	}

	UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] TV video requested 1 second after final butterfly. ScreenMesh=%s Slot=0 File=%s"), *GetNameSafe(TVMesh), *PackagedVideoPath);
}

void AKumaChapterOneDirector::RestoreTVOriginalMaterial()
{
	if (ActiveTVMesh)
	{
		ActiveTVMesh->SetMaterial(0, OriginalTVMaterial);
		UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] TV screen material restored after TV video."));
	}

	ActiveTVMesh = nullptr;
	OriginalTVMaterial = nullptr;
}

void AKumaChapterOneDirector::HandleTVMediaOpened(FString OpenedUrl)
{
	if (ActiveTVMediaPlayer)
	{
		ActiveTVMediaPlayer->Play();
	}
	UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] TV video opened and playing: %s"), *OpenedUrl);
}

void AKumaChapterOneDirector::HandleTVMediaOpenFailed(FString FailedUrl)
{
	UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] TV video failed to open: %s"), *FailedUrl);
	RestoreTVOriginalMaterial();
}

void AKumaChapterOneDirector::HandleTVVideoEnded()
{
	if (ActiveTVMediaPlayer)
	{
		ActiveTVMediaPlayer->Pause();
	}
	RestoreTVOriginalMaterial();
}

void AKumaChapterOneDirector::StartHankCall()
{
	HankSequencePlayer = CreateSequencePlayer(HankSequence, true, HankSequenceActor);
	if (HankSequencePlayer)
	{
		HankSequencePlayer->PlayLooping(-1);
	}

	PlayDialogue(KumaChapterOne::HankCall, BuildHankDialogue());
}

void AKumaChapterOneDirector::StartMotherEnter()
{
	bMotherEnterSequenceFinished = false;
	bMotherEnterDialogueFinished = false;
	MotherEnterSequencePlayer = CreateSequencePlayer(MotherEnterSequence, false, MotherEnterSequenceActor);
	if (!MotherEnterSequencePlayer)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] Mother entrance sequence could not start. Continuing with the timed introduction dialogue."));
		bMotherEnterSequenceFinished = true;
		GetWorldTimerManager().SetTimer(MotherEnterDialogueTimerHandle, this, &AKumaChapterOneDirector::StartMotherEnterDialogue, MotherEnterDialogueDelaySeconds, false);
		return;
	}

	MotherEnterSequencePlayer->OnFinished.AddDynamic(this, &AKumaChapterOneDirector::HandleMotherEnterSequenceFinished);
	MotherEnterSequencePlayer->SetCompletionModeOverride(EMovieSceneCompletionModeOverride::ForceKeepState);
	MotherEnterSequencePlayer->Play();
	GetWorldTimerManager().SetTimer(MotherEnterDialogueTimerHandle, this, &AKumaChapterOneDirector::StartMotherEnterDialogue, MotherEnterDialogueDelaySeconds, false);
}

void AKumaChapterOneDirector::StartMotherEnterDialogue()
{
	PlayDialogue(KumaChapterOne::MotherEnter, BuildMotherEnterDialogue());
}

void AKumaChapterOneDirector::StartMotherConversation()
{
	PlayDialogue(KumaChapterOne::MotherConversation, BuildMotherConversation());
}

void AKumaChapterOneDirector::StartMotherExit()
{
	bMotherExitSequenceFinished = false;
	bMotherExitDialogueFinished = false;
	MotherExitSequencePlayer = CreateSequencePlayer(MotherExitSequence, false, MotherExitSequenceActor);
	if (!MotherExitSequencePlayer)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] Mother exit sequence could not start. Starting the exit dialogue immediately."));
		bMotherExitSequenceFinished = true;
		PlayDialogue(KumaChapterOne::MotherExit, BuildMotherExitDialogue());
		return;
	}

	MotherExitSequencePlayer->OnFinished.AddDynamic(this, &AKumaChapterOneDirector::HandleMotherExitSequenceFinished);
	MotherExitSequencePlayer->SetCompletionModeOverride(EMovieSceneCompletionModeOverride::ForceKeepState);
	MotherExitSequencePlayer->Play();
}

void AKumaChapterOneDirector::FinishBeforeMiniGame0()
{
	if (bHasFinished)
	{
		return;
	}

	bHasFinished = true;
	UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] Chapter 1 cinematic is complete. MiniGame 0 is ready to start."));
	OnChapterOneReadyForMiniGame0.Broadcast();
	StartMiniGame0();
}

void AKumaChapterOneDirector::TryFinishBeforeMiniGame0()
{
	if (bMotherExitSequenceFinished && bMotherExitDialogueFinished)
	{
		FinishBeforeMiniGame0();
	}
}

void AKumaChapterOneDirector::CreateDialogueWidget()
{
	if (DialogueWidget)
	{
		return;
	}

	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] Dialogue box could not be created because no player controller was found."));
		return;
	}

	DialogueWidget = CreateWidget<UKumaDialogueBoxWidget>(PlayerController, UKumaDialogueBoxWidget::StaticClass());
	if (DialogueWidget)
	{
		DialogueWidget->AddToViewport(10);
		if (UKumaDialogueSubsystem* DialogueSubsystem = GetDialogueSubsystem())
		{
			DialogueSubsystem->RegisterDialogueWidget(DialogueWidget);
		}
		else
		{
			DialogueWidget->SetVisibility(ESlateVisibility::Collapsed);
			UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] Dialogue widget was created, but the dialogue subsystem was unavailable."));
		}
	}
}

void AKumaChapterOneDirector::CreateChapterIntroWidget()
{
	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] No player controller was found. Skipping the chapter title UI."));
		StartRoomNarration();
		return;
	}

	ChapterIntroWidget = CreateWidget<UKumaChapterIntroWidget>(PlayerController, UKumaChapterIntroWidget::StaticClass());
	if (!ChapterIntroWidget)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] Chapter title UI could not be created. Skipping directly to narration."));
		StartRoomNarration();
		return;
	}

	ChapterIntroWidget->SetChapterInfo(FText::FromString(TEXT("CHAPTER 1")), FText::FromString(TEXT("My Home")));
	ChapterIntroWidget->OnIntroFinished.AddUObject(this, &AKumaChapterOneDirector::StartRoomNarration);
	ChapterIntroWidget->AddToViewport(100);
	ChapterIntroWidget->PlayIntro(IntroHoldSeconds, IntroFadeSeconds);
}

void AKumaChapterOneDirector::SetPlayerArmInputEnabled(bool bEnabled) const
{
	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	UArmControlComponent* ArmControl = PlayerPawn ? PlayerPawn->FindComponentByClass<UArmControlComponent>() : nullptr;
	if (!ArmControl)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] Player arm control was not found. Arm input was not changed."));
		return;
	}

	ArmControl->SetArmInputEnabled(bEnabled);
}

ULevelSequencePlayer* AKumaChapterOneDirector::CreateSequencePlayer(const TSoftObjectPtr<ULevelSequence>& SequenceAsset, bool bLooping, TObjectPtr<ALevelSequenceActor>& OutSequenceActor, bool bPauseAtEnd) const
{
	OutSequenceActor = nullptr;
	UWorld* World = GetWorld();
	ULevelSequence* LoadedSequence = SequenceAsset.LoadSynchronous();
	if (!World || !LoadedSequence)
	{
		UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] Failed to load a required Level Sequence: %s"), *SequenceAsset.ToSoftObjectPath().ToString());
		return nullptr;
	}

	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.LoopCount.Value = bLooping ? -1 : 0;
	PlaybackSettings.bPauseAtEnd = bPauseAtEnd;
	ALevelSequenceActor* CreatedSequenceActor = nullptr;
	ULevelSequencePlayer* SequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(World, LoadedSequence, PlaybackSettings, CreatedSequenceActor);
	OutSequenceActor = CreatedSequenceActor;
	if (!SequencePlayer || !OutSequenceActor)
	{
		UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] Failed to create a playback actor for Level Sequence: %s"), *LoadedSequence->GetPathName());
		return nullptr;
	}

	OutSequenceActor->SetReplicatePlayback(false);
	SequencePlayer->SetDisableCameraCuts(false);
	UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] Created sequence player. Sequence=%s Actor=%s Looping=%s"), *LoadedSequence->GetPathName(), *OutSequenceActor->GetName(), bLooping ? TEXT("true") : TEXT("false"));
	return SequencePlayer;
}

void AKumaChapterOneDirector::PlayDialogue(FName OwnerId, const TArray<FKumaDialogueLine>& Lines) const
{
	if (UKumaDialogueSubsystem* DialogueSubsystem = GetDialogueSubsystem())
	{
		DialogueSubsystem->PlayDialogueSequence(OwnerId, Lines);
		return;
	}

	UE_LOG(LogKumaChapterOne, Error, TEXT("[KumaChapterOne] Dialogue subsystem is unavailable. Owner=%s"), *OwnerId.ToString());
}

FKumaDialogueLine AKumaChapterOneDirector::MakeAutoLine(FName LineId, FName SpeakerId, const TCHAR* Text) const
{
	FKumaDialogueLine Line;
	Line.LineId = LineId;
	Line.SpeakerId = SpeakerId;
	Line.Text = FText::FromString(Text);
	Line.Options.TypingSpeed = TypingCharactersPerSecond;
	Line.Options.AdvancePolicy = EKumaDialogueAdvancePolicy::AutoNext;
	Line.Options.AutoAdvanceDelay = AutoAdvanceDelaySeconds;
	Line.Options.bAllowSkipTyping = false;
	Line.Options.bCloseWhenFinished = true;
	Line.Options.bBlockGameplayInput = true;
	return Line;
}

FKumaDialogueLine AKumaChapterOneDirector::MakeInputLine(FName LineId, FName SpeakerId, const TCHAR* Text) const
{
	FKumaDialogueLine Line = MakeAutoLine(LineId, SpeakerId, Text);
	Line.Options.AdvancePolicy = EKumaDialogueAdvancePolicy::WaitForInput;
	Line.Options.bAdvanceWithSpace = true;
	return Line;
}

UKumaDialogueSubsystem* AKumaChapterOneDirector::GetDialogueSubsystem() const
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UKumaDialogueSubsystem>();
	}

	return nullptr;
}

TArray<FKumaDialogueLine> AKumaChapterOneDirector::BuildRoomNarration() const
{
	return {
		MakeAutoLine(TEXT("CH01_ROOM_01"), KumaChapterOne::Tomas, TEXT("새들이 지저귄다")),
		MakeAutoLine(TEXT("CH01_ROOM_02"), KumaChapterOne::Tomas, TEXT("아래층에서 어머니가 요리를 하시는 것 같다.")),
		MakeAutoLine(TEXT("CH01_ROOM_03"), KumaChapterOne::Tomas, TEXT("평범한 오후다. 지루하고, 반복적이다."))
	};
}

TArray<FKumaDialogueLine> AKumaChapterOneDirector::BuildHankDialogue() const
{
	return {
		MakeInputLine(TEXT("CH01_HANK_01"), KumaChapterOne::Hank, TEXT("여보세요? 토마스! 행크 삼촌이야 잘 지내니?")),
		MakeInputLine(TEXT("CH01_HANK_02"), KumaChapterOne::Hank, TEXT("잘 지낸다고 할 수는 없으려나.. 그래도 요즘은 건강하다고 하던데")),
		MakeInputLine(TEXT("CH01_HANK_03"), KumaChapterOne::Hank, TEXT("애니도 목소리가 많이 좋아졌어 나한테 군용 의료기기에 대해 이것저것 물어보더라고")),
		MakeInputLine(TEXT("CH01_HANK_04"), KumaChapterOne::Hank, TEXT("너도 알다시피 그.. 열병 이후 많이 힘들어 했었잖아")),
		MakeInputLine(TEXT("CH01_HANK_05"), KumaChapterOne::Tomas, TEXT("열병, 내가 움직일 수 없는 이유이기도 하다. 이런 시골마을, 그리고 전쟁까지 겹쳤었으니 약이 제대로 도달할 수 없는건 당연했다.")),
		MakeInputLine(TEXT("CH01_HANK_06"), KumaChapterOne::Tomas, TEXT("1942년 내가 세살이던 그 여름 열병은 아버지를 죽였다.")),
		MakeInputLine(TEXT("CH01_HANK_07"), KumaChapterOne::Tomas, TEXT("그리고 같은해 가을, 열병은 나한테 찾아왔다. 운이 좋게도 살아남았지만, 그 이후로 난 아무것도 움직일 수 없었다.")),
		MakeInputLine(TEXT("CH01_HANK_08"), KumaChapterOne::Hank, TEXT("자동응답기는 잘 작동하고 있니? 여기선 확인할수가 없네")),
		MakeInputLine(TEXT("CH01_HANK_09"), KumaChapterOne::Hank, TEXT("이 삼촌은 새로운 루트를 구상중이야. 전쟁 이후 확실히 기회의 땅은 아시아가 맞았어")),
		MakeInputLine(TEXT("CH01_HANK_10"), KumaChapterOne::Hank, TEXT("이번 루트가 완성되면 어마어마한 물류 행렬이 이어질거고, 전 세계의 장사꾼은 내 이름을 알게 될테지")),
		MakeInputLine(TEXT("CH01_HANK_11"), KumaChapterOne::Hank, TEXT("부두 근처 산을 뚫어 터널을 만들려고 인부를 모아놨어, 암반이 꽤 단단하긴 하지만 충분한 다이너마이트만 있으면 문제될건 없을거야")),
		MakeInputLine(TEXT("CH01_HANK_12"), KumaChapterOne::Hank, TEXT("아차차 또 신나서 떠들어 버렸네.")),
		MakeInputLine(TEXT("CH01_HANK_13"), KumaChapterOne::Hank, TEXT("아무튼 이번 건 만 잘 해결되면 다시 집으로 돌아갈 생각이야")),
		MakeInputLine(TEXT("CH01_HANK_14"), KumaChapterOne::Hank, TEXT("애니랑 너 정도는 평생 도와줄 수 있을 돈이 생길거거든")),
		MakeInputLine(TEXT("CH01_HANK_15"), KumaChapterOne::Hank, TEXT("다시 일하러 가야겠네 항상 응원한다 토마스. 잘 지내렴"))
	};
}

TArray<FKumaDialogueLine> AKumaChapterOneDirector::BuildMotherEnterDialogue() const
{
	return {
		MakeAutoLine(TEXT("CH01_MOTHER_ENTER_01"), KumaChapterOne::Tomas, TEXT("나의 어머니다. 애니 칼드웰"))
	};
}

TArray<FKumaDialogueLine> AKumaChapterOneDirector::BuildMotherConversation() const
{
	return {
		MakeInputLine(TEXT("CH01_MOTHER_02"), KumaChapterOne::Annie, TEXT("오 아가 일어났니? 어디 아프진 않지?")),
		MakeInputLine(TEXT("CH01_MOTHER_03"), KumaChapterOne::Annie, TEXT("오늘은 교회에 가보려고 해")),
		MakeInputLine(TEXT("CH01_MOTHER_04"), KumaChapterOne::Annie, TEXT("신부님에게 드릴 쿠키도 구웠단다")),
		MakeInputLine(TEXT("CH01_MOTHER_05"), KumaChapterOne::Tomas, TEXT("조셉 신부님 이야기다. 신부님은 좋은 사람이다. 학교에 갈 수 없는 나를 위해 수요일마다 영어를 가르쳐주셨다.")),
		MakeInputLine(TEXT("CH01_MOTHER_06"), KumaChapterOne::Tomas, TEXT("그렇다고 신을 믿진 않는다. 신이 있다면 우리 가족을 싫어하는게 분명할거다.")),
		MakeInputLine(TEXT("CH01_MOTHER_07"), KumaChapterOne::Annie, TEXT("불은 켜둘게 아가 해가 지기 전에 돌아올거니 너무 걱정하지 마렴"))
	};
}

TArray<FKumaDialogueLine> AKumaChapterOneDirector::BuildMotherExitDialogue() const
{
	return {
		MakeInputLine(TEXT("CH01_EXIT_01"), KumaChapterOne::Tomas, TEXT("다시 혼자다.")),
		MakeInputLine(TEXT("CH01_EXIT_02"), KumaChapterOne::Tomas, TEXT("어느 시골이던 오락거리가 많지 않은건 당연하지만, 나에게는 더더욱 오락거리가 없다.")),
		MakeInputLine(TEXT("CH01_EXIT_03"), KumaChapterOne::Tomas, TEXT("이건 내가 수십번도 더한 '쳐다보기' 게임이다.")),
		MakeInputLine(TEXT("CH01_EXIT_04"), KumaChapterOne::Tomas, TEXT("눈을 움직여 뭐라도 찾아본다. 먼지, 햇빛 운 좋으면 작은 새나 다람쥐까지"))
	};
}

void AKumaChapterOneDirector::HandleDialogueSequenceFinished(FName OwnerId, FName LastLineId)
{
	if (OwnerId == KumaChapterOne::RoomNarration)
	{
		StartHankCall();
		return;
	}

	if (OwnerId == KumaChapterOne::HankCall)
	{
		if (HankSequencePlayer)
		{
			HankSequencePlayer->Stop();
		}

		StartMotherEnter();
		return;
	}

	if (OwnerId == KumaChapterOne::MotherEnter)
	{
		bMotherEnterDialogueFinished = true;
		TryStartMotherConversation();
		return;
	}

	if (OwnerId == KumaChapterOne::MotherConversation)
	{
		StartMotherExit();
		return;
	}

	if (OwnerId == KumaChapterOne::MotherExit)
	{
		bMotherExitDialogueFinished = true;
		TryFinishBeforeMiniGame0();
		return;
	}

	if (OwnerId == KumaChapterOne::MiniGameFirstFound)
	{
		PlayButterflyMove(1);
		return;
	}

	if (OwnerId == KumaChapterOne::MiniGameSecondFound)
	{
		PlayButterflyMove(2);
		return;
	}

	if (OwnerId == KumaChapterOne::MiniGameEnd)
	{
		ShowChapterEndMenu();
	}
}

void AKumaChapterOneDirector::HandleMotherEnterSequenceFinished()
{
	if (MotherEnterSequencePlayer)
	{
		MotherEnterSequencePlayer->OnFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleMotherEnterSequenceFinished);
	}

	bMotherEnterSequenceFinished = true;
	TryStartMotherConversation();
}

void AKumaChapterOneDirector::TryStartMotherConversation()
{
	if (bMotherEnterSequenceFinished && bMotherEnterDialogueFinished)
	{
		StartMotherConversation();
	}
}

void AKumaChapterOneDirector::HandleMotherExitSequenceFinished()
{
	if (MotherExitSequencePlayer)
	{
		MotherExitSequencePlayer->OnFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleMotherExitSequenceFinished);
	}

	bMotherExitSequenceFinished = true;
	PlayDialogue(KumaChapterOne::MotherExit, BuildMotherExitDialogue());
}

void AKumaChapterOneDirector::StartMiniGame0()
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	SetPlayerArmInputEnabled(false);
	PC->SetIgnoreMoveInput(true);
	SetMiniGameLookInput(false);
	MiniGame0Widget = CreateWidget<UKumaMiniGame0Widget>(PC, UKumaMiniGame0Widget::StaticClass());
	if (MiniGame0Widget) { MiniGame0Widget->AddToViewport(500); MiniGame0Widget->BeginMiniGame(); }
	PlayButterflyMove(0);
}

void AKumaChapterOneDirector::PlayButterflyMove(int32 MoveIndex)
{
	if (!ButterflySequences[MoveIndex].ToSoftObjectPath().IsValid()) return;
	bMiniGame0Searching = false;
	SetMiniGameLookInput(false);
	if (ButterflySequencePlayer && ButterflySequencePlayer->IsPaused())
	{
		// The previous Spawnable stays visible while searching. Remove it only
		// once the player has found it and the next butterfly move is beginning.
		ButterflySequencePlayer->Stop();
	}
	ButterflyMoveIndex = MoveIndex;
	ButterflySequencePlayer = CreateSequencePlayer(ButterflySequences[MoveIndex], false, ButterflySequenceActor, true);
	if (!ButterflySequencePlayer) { BeginButterflySearch(); return; }
	// The butterfly should move, but its sequence must never take over the
	// fixed player camera used for the look mini-game.
	ButterflySequencePlayer->SetDisableCameraCuts(true);
	// Do not restore a butterfly's transform when a move reaches its last frame.
	// This applies to all three ButterflySequences entries.
	ButterflySequenceActor->PlaybackSettings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceKeepState;
	ButterflySequencePlayer->SetCompletionModeOverride(EMovieSceneCompletionModeOverride::ForceKeepState);
	ButterflySequencePlayer->OnFinished.AddDynamic(this, &AKumaChapterOneDirector::HandleButterflySequenceFinished);
	ButterflySequencePlayer->Play();
}

void AKumaChapterOneDirector::HandleButterflySequenceFinished()
{
	if (ButterflySequencePlayer) ButterflySequencePlayer->OnFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleButterflySequenceFinished);

	bool bButterflyRetained = false;
	for (TActorIterator<AActor> ActorIt(GetWorld()); ActorIt; ++ActorIt)
	{
		AActor* ButterflyActor = *ActorIt;
		if (IsButterflyHit(ButterflyActor))
		{
			bButterflyRetained = true;
			UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] Butterfly retained after move %d at %s"), ButterflyMoveIndex + 1, *ButterflyActor->GetActorLocation().ToCompactString());
		}
	}
	if (!bButterflyRetained)
	{
		UE_LOG(LogKumaChapterOne, Warning, TEXT("[KumaChapterOne] No retained butterfly actor was found after move %d."), ButterflyMoveIndex + 1);
	}
	BeginButterflySearch();
}

void AKumaChapterOneDirector::BeginButterflySearch()
{
	bMiniGame0Searching = true;
	SetMiniGameLookInput(true);
}

bool AKumaChapterOneDirector::IsButterflyHit(AActor* HitActor) const
{
	if (!HitActor) return false;
	if (HitActor->GetName().Contains(TEXT("Butterfly"), ESearchCase::IgnoreCase)) return true;
	if (const USkeletalMeshComponent* MeshComponent = HitActor->FindComponentByClass<USkeletalMeshComponent>())
	{
		if (const USkeletalMesh* Mesh = MeshComponent->GetSkeletalMeshAsset()) return Mesh->GetName().Contains(TEXT("Butterfly"), ESearchCase::IgnoreCase);
	}
	return false;
}

void AKumaChapterOneDirector::HandleButterflyFound()
{
	bMiniGame0Searching = false;
	SetMiniGameLookInput(false);
	if (ButterflyMoveIndex == 0)
	{
		TArray<FKumaDialogueLine> Lines;
		Lines.Add(MakeAutoLine(TEXT("MG0_01"), KumaChapterOne::Tomas, TEXT("여기 있구나 나비야.")));
		Lines.Add(MakeAutoLine(TEXT("MG0_02"), KumaChapterOne::Tomas, TEXT("이번엔 어디로 가니?")));
		PlayDialogue(KumaChapterOne::MiniGameFirstFound, Lines);
	}
	else if (ButterflyMoveIndex == 1)
	{
		TArray<FKumaDialogueLine> Lines;
		Lines.Add(MakeAutoLine(TEXT("MG0_03"), KumaChapterOne::Tomas, TEXT("거긴 태양이 아닌데")));
		PlayDialogue(KumaChapterOne::MiniGameSecondFound, Lines);
	}
	else
	{
		if (UKumaGameInstance* GameInstance = GetGameInstance<UKumaGameInstance>())
		{
			GameInstance->StopChapterAmbience();
		}
		ScheduleTVVideoAfterFinalButterfly();
		PlayTVSequence();
	}
}

void AKumaChapterOneDirector::PlayTVSequence()
{
	SetMiniGameLookInput(false);
	TVSequencePlayer = CreateSequencePlayer(TVSequence, false, TVSequenceActor);
	if (!TVSequencePlayer) { HandleTVSequenceFinished(); return; }
	TVSequencePlayer->OnFinished.AddDynamic(this, &AKumaChapterOneDirector::HandleTVSequenceFinished);
	TVSequencePlayer->Play();
}

void AKumaChapterOneDirector::HandleTVSequenceFinished()
{
	if (TVSequencePlayer) TVSequencePlayer->OnFinished.RemoveDynamic(this, &AKumaChapterOneDirector::HandleTVSequenceFinished);
	TArray<FKumaDialogueLine> Lines;
	Lines.Add(MakeAutoLine(TEXT("MG0_04"), KumaChapterOne::Tomas, TEXT("깜짝이야! 고장난건가?")));
	Lines.Add(MakeInputLine(TEXT("MG0_05"), KumaChapterOne::Tomas, TEXT("눈이 뻐근하다. 오늘은 여기까지 해야겠다.")));
	Lines.Add(MakeInputLine(TEXT("MG0_06"), KumaChapterOne::Tomas, TEXT("이렇게 달리 할 일이 없으면, 자야한다. 더 있으면 깨어있는 것 자체가 고통스러워진다.")));
	if (MiniGame0Widget) MiniGame0Widget->EndMiniGame();
	PlayDialogue(KumaChapterOne::MiniGameEnd, Lines);
}

void AKumaChapterOneDirector::ShowChapterEndMenu()
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	ChapterEndWidget = CreateWidget<UKumaChapterEndWidget>(PC, UKumaChapterEndWidget::StaticClass());
	if (!ChapterEndWidget) return;
	ChapterEndWidget->AddToViewport(1000);
	PC->SetIgnoreLookInput(true);
	PC->SetIgnoreMoveInput(true);
	PC->SetShowMouseCursor(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(ChapterEndWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
	ChapterEndWidget->OnNextChapterClicked.AddLambda([this]() { if (UKumaGameInstance* GI = GetGameInstance<UKumaGameInstance>()) GI->OpenChapterTwo(); });
	ChapterEndWidget->OnMainMenuClicked.AddLambda([this]() { UGameplayStatics::OpenLevel(this, FName(TEXT("StartScene"))); });
	ChapterEndWidget->OnQuitClicked.AddLambda([PC]() { UKismetSystemLibrary::QuitGame(PC, PC, EQuitPreference::Quit, false); });
}

void AKumaChapterOneDirector::SetMiniGameLookInput(bool bEnabled) const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	PC->ResetIgnoreLookInput();
	PC->SetIgnoreLookInput(!bEnabled);
	if (bEnabled && PC->GetPawn())
	{
		// Butterfly sequences can leave the controller viewing a cinematic camera.
		// Restore the player pawn camera before allowing free look.
		PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
	}
	if (AAMPPlayerCharacter* PlayerCharacter = Cast<AAMPPlayerCharacter>(PC->GetPawn()))
	{
		PlayerCharacter->SetMiniGameLookCameraEnabled(bEnabled);
	}
	PC->SetShowMouseCursor(false);
	FInputModeGameOnly InputMode;
	PC->SetInputMode(InputMode);
	UE_LOG(LogKumaChapterOne, Log, TEXT("[KumaChapterOne] MiniGame look allowed=%s ignored=%s controller=%s pawn=%s"), bEnabled ? TEXT("true") : TEXT("false"), PC->IsLookInputIgnored() ? TEXT("true") : TEXT("false"), *GetNameSafe(PC), *GetNameSafe(PC->GetPawn()));
}
