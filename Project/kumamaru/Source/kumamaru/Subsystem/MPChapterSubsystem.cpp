#include "MPChapterSubsystem.h"
#include "MPDialogueSubsystem.h"
#include "MiniGame/MPMiniGameBase.h"
#include "UI/MPScreenWidget.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPChapter, Log, All);

bool UMPChapterSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMPChapterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	DialogueSubsystem = Collection.InitializeDependency<UMPDialogueSubsystem>();
	if (!IsValid(DialogueSubsystem))
	{
		UE_LOG(LogMPChapter, Warning, TEXT("다이얼로그 서브시스템 의존성 초기화 실패"));
	}
}

void UMPChapterSubsystem::Deinitialize()
{
	//상태 초기화만, 콜백 호출 없음
	ChapterFinishedCallback.Unbind();
	RunningSteps.Reset();
	FlowIndex = INDEX_NONE;
	CurrentChapterData = nullptr;
	DialogueSubsystem = nullptr;
	BackgroundAudio = nullptr;		//컴포넌트는 월드와 함께 정리됨
	KeptSequenceActors.Reset();

	Super::Deinitialize();
}

void UMPChapterSubsystem::StartChapter(UMPChapterData* ChapterData)
{
	StartChapter(ChapterData, FMPOnExecutionFinished());
}

bool UMPChapterSubsystem::StartChapter(UMPChapterData* ChapterData, FMPOnExecutionFinished OnFinished, FName StartStepID)
{
	if (!IsValid(ChapterData))
	{
		UE_LOG(LogMPChapter, Warning, TEXT("StartChapter 실패 - ChapterData가 없음"));
		return false;
	}

	if (ChapterData->GetSteps().IsEmpty())
	{
		UE_LOG(LogMPChapter, Warning, TEXT("StartChapter 실패 - '%s'에 Step이 없음"), *ChapterData->GetName());
		return false;
	}

	if (IsValid(CurrentChapterData))		//실행중인 챕터가 있는지 확인
	{
		UE_LOG(LogMPChapter, Warning, TEXT("StartChapter 실패 - 이미 실행 중인 챕터 '%s'가 있음 (요청: '%s')"),
			*CurrentChapterData->GetName(), *ChapterData->GetName());
		return false;
	}

	const bool bHasDialogueStep = ChapterData->GetSteps().ContainsByPredicate([](const FMPStep& Step)
	{
		return Step.StepType == EMPStepType::DialogueBlock;
	});
	const UMPDialogueData* DialogueData = ChapterData->GetDialogueData();

	if (bHasDialogueStep && !IsValid(DialogueData))		//IsDataValid와 같은 규칙
	{
		UE_LOG(LogMPChapter, Warning, TEXT("StartChapter 실패 - '%s'에 대사 스텝이 있지만 DialogueData가 비어 있음"),
			*ChapterData->GetName());
		return false;
	}

	if (!IsValid(DialogueSubsystem))
	{
		UE_LOG(LogMPChapter, Warning, TEXT("StartChapter 실패 - 대사 서브시스템이 없음"));
		return false;
	}

	if (DialogueSubsystem->IsDialoguePlaying())
	{
		UE_LOG(LogMPChapter, Warning, TEXT("StartChapter 실패 - 다른 대사가 재생 중"));
		return false;
	}

	int32 StartIndex = 0;
	if (!StartStepID.IsNone())
	{
		StartIndex = ChapterData->GetSteps().IndexOfByPredicate([StartStepID](const FMPStep& Step)
		{
			return Step.StepID == StartStepID;
		});
		if (StartIndex == INDEX_NONE)
		{
			UE_LOG(LogMPChapter, Warning, TEXT("'%s'에 StepID '%s'가 없음 (데이터가 바뀜?) - 처음부터 시작"),
				*ChapterData->GetName(), *StartStepID.ToString());
			StartIndex = 0;
		}
	}

	DialogueSubsystem->SetDialogueData(DialogueData);	//대사 스텝이 없으면 nullptr로 비워 이전 챕터 데이터가 남지 않게

	CurrentChapterData = ChapterData;
	ChapterFinishedCallback = MoveTemp(OnFinished);
	++ChapterRunSerial;
	FlowIndex = StartIndex;

	StartBackgroundSound(ChapterData->GetBackgroundSound().LoadSynchronous());
	StartStep(StartIndex);
	return true;
}

void UMPChapterSubsystem::StartBackgroundSound(USoundBase* Sound)
{
	StopBackgroundSound();
	if (!Sound)
	{
		return;
	}

	BackgroundAudio = UGameplayStatics::SpawnSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (BackgroundAudio)
	{
		BackgroundAudio->OnAudioFinished.AddDynamic(this, &UMPChapterSubsystem::HandleBackgroundSoundFinished);
	}
}

void UMPChapterSubsystem::StopBackgroundSound()
{
	if (BackgroundAudio)
	{
		BackgroundAudio->OnAudioFinished.RemoveDynamic(this, &UMPChapterSubsystem::HandleBackgroundSoundFinished);
		BackgroundAudio->Stop();
		BackgroundAudio = nullptr;
	}
}

void UMPChapterSubsystem::HandleBackgroundSoundFinished()
{
	if (BackgroundAudio)
	{
		BackgroundAudio->Play(0.f);		//사운드 에셋이 Loop가 아니어도 반복
	}
}

void UMPChapterSubsystem::AbortChapter()
{
	if (!IsChapterRunning())
	{
		return;
	}

	UE_LOG(LogMPChapter, Log, TEXT("[Chapter] '%s' 중단 요청"), *CurrentChapterData->GetName());
	FinishChapter(EMPFinishResult::Skipped);
}

void UMPChapterSubsystem::SendSignal(FName Signal)
{
	if (Signal.IsNone())
	{
		return;
	}

	UE_LOG(LogMPChapter, Log, TEXT("[Chapter] Signal '%s'"), *Signal.ToString());

	//신호 하나가 대사 종료 → 다음 스텝 시작으로 이어져 새 스텝까지 넘기지 않도록 지금 위치를 먼저 기억
	const int32 WaitingIndex = FlowIndex;
	const uint32 RunSerial = ChapterRunSerial;

	if (IsValid(DialogueSubsystem))
	{
		DialogueSubsystem->ReceiveSignal(Signal);
	}

	if (RunSerial != ChapterRunSerial || !IsChapterRunning() || WaitingIndex != FlowIndex)
	{
		return;
	}

	const TArray<FMPStep>& Steps = CurrentChapterData->GetSteps();
	if (Steps.IsValidIndex(WaitingIndex)
		&& Steps[WaitingIndex].AdvancePolicy == EMPStepAdvancePolicy::OnSignal
		&& Steps[WaitingIndex].AdvanceSignal == Signal)
	{
		AdvanceFrom(WaitingIndex);		//스텝 자신은 RunningSteps에 남아 계속 실행
	}
}

void UMPChapterSubsystem::StartStep(int32 StepIndex)
{
	const TArray<FMPStep>& Steps = CurrentChapterData->GetSteps();
	if (!Steps.IsValidIndex(StepIndex))
	{
		UE_LOG(LogMPChapter, Warning, TEXT("잘못된 StepIndex: %d"), StepIndex);
		FinishChapter(EMPFinishResult::Failed);
		return;
	}

	const FMPStep& Step = Steps[StepIndex];
	const EMPStepAdvancePolicy Policy = Step.AdvancePolicy;		//스텝 시작 중에 챕터가 끝날 수 있으므로 미리 복사
	const uint32 RunSerial = ChapterRunSerial;

	if (Step.bIsCheckpoint)
	{
		if (RunningSteps.IsEmpty())
		{
			OnCheckpointReached.Broadcast(CurrentChapterData, Step.StepID);
			if (RunSerial != ChapterRunSerial || !IsChapterRunning())
			{
				return;		//BP가 저장 이벤트 안에서 챕터를 멈췄음
			}
		}
		else
		{
			//RunToEnd 스텝은 검증에서 구간을 알 수 없어 여기서 확인 (이어하면 그 스텝이 다시 켜지지 않음)
			UE_LOG(LogMPChapter, Warning, TEXT("체크포인트 '%s' 저장 건너뜀 - 뒤에서 도는 스텝 %d개가 아직 실행 중"),
				*Step.StepID.ToString(), RunningSteps.Num());
		}
	}

	FMPRunningStep Running;
	Running.StepIndex = StepIndex;

	switch (Step.StepType)
	{
	case EMPStepType::DialogueBlock:
	{
		if (!IsValid(DialogueSubsystem))
		{
			UE_LOG(LogMPChapter, Warning, TEXT("현재 다이얼로그 서브시스템이 유효하지 않음"));
			FinishChapter(EMPFinishResult::Failed);
			return;
		}

		Running.Stop = FSimpleDelegate::CreateUObject(DialogueSubsystem.Get(), &UMPDialogueSubsystem::StopDialogue);
		RunningSteps.Add(MoveTemp(Running));

		if (!DialogueSubsystem->PlayDialogueBlock(Step.DialogueBlockID,
			FMPOnExecutionFinished::CreateUObject(this, &UMPChapterSubsystem::HandleStepFinished, StepIndex)))
		{
			UE_LOG(LogMPChapter, Warning, TEXT("다이얼로그 재생에 실패함 - StepID: %s"), *Step.StepID.ToString());
			FinishChapter(EMPFinishResult::Failed);
			return;
		}
		break;
	}

	case EMPStepType::MiniGame:
	{
		UClass* MiniGameClass = Step.MiniGameClass.LoadSynchronous();
		AMPMiniGameBase* MiniGame = MiniGameClass ? GetWorld()->SpawnActor<AMPMiniGameBase>(MiniGameClass) : nullptr;
		if (!MiniGame)
		{
			UE_LOG(LogMPChapter, Warning, TEXT("미니게임 Spawn 실패 - StepID: %s, Class: %s"),
				*Step.StepID.ToString(), *Step.MiniGameClass.ToString());
			FinishChapter(EMPFinishResult::Failed);
			return;
		}

		Running.Stop = FSimpleDelegate::CreateUObject(MiniGame, &AMPMiniGameBase::StopMiniGame);
		RunningSteps.Add(MoveTemp(Running));

		MiniGame->StartMiniGame(FMPOnExecutionFinished::CreateUObject(this, &UMPChapterSubsystem::HandleStepFinished, StepIndex));
		break;
	}

	case EMPStepType::Sequence:
	{
		ULevelSequence* Sequence = Step.SequenceAsset.LoadSynchronous();

		FMovieSceneSequencePlaybackSettings Settings;
		Settings.LoopCount.Value = Step.bLoop ? -1 : 0;		//-1 = 무한 반복

		ALevelSequenceActor* SequenceActor = nullptr;
		ULevelSequencePlayer* Player = Sequence
			? ULevelSequencePlayer::CreateLevelSequencePlayer(GetWorld(), Sequence, Settings, SequenceActor)
			: nullptr;

		if (!Player || !SequenceActor)
		{
			UE_LOG(LogMPChapter, Warning, TEXT("시퀀스 재생 실패 - StepID: %s, Sequence: %s"),
				*Step.StepID.ToString(), *Step.SequenceAsset.ToString());
			FinishChapter(EMPFinishResult::Failed);
			return;
		}

		//Stop()은 OnFinished를 부르지 않으므로 멈출 때 완료 신호가 오지 않음
		Running.Stop = FSimpleDelegate::CreateWeakLambda(SequenceActor, [SequenceActor]()
		{
			SequenceActor->GetSequencePlayer()->Stop();
			SequenceActor->Destroy();
		});
		RunningSteps.Add(MoveTemp(Running));

		if (Step.bKeepFinalState)
		{
			Player->SetCompletionModeOverride(EMovieSceneCompletionModeOverride::ForceKeepState);
		}

		const bool bKeep = Step.bKeepFinalState;
		TWeakObjectPtr<ALevelSequenceActor> WeakActor = SequenceActor;
		Player->OnNativeFinished.BindWeakLambda(this, [this, StepIndex, WeakActor, bKeep]()
		{
			if (ALevelSequenceActor* FinishedActor = WeakActor.Get())
			{
				if (bKeep)
				{
					KeptSequenceActors.Add(FinishedActor);	//지우면 꺼낸 캐릭터도 사라지므로 챕터 끝까지 둠
				}
				else
				{
					FinishedActor->SetLifeSpan(0.01f);		//플레이어 업데이트 도중이라 바로 Destroy하지 않음
				}
			}
			HandleStepFinished(EMPFinishResult::Completed, StepIndex);
		});

		Player->Play();
		break;
	}

	case EMPStepType::Screen:
	{
		UClass* ScreenClass = Step.ScreenClass.LoadSynchronous();
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		UMPScreenWidget* Screen = (ScreenClass && PlayerController)
			? CreateWidget<UMPScreenWidget>(PlayerController, ScreenClass)
			: nullptr;

		if (!Screen)
		{
			UE_LOG(LogMPChapter, Warning, TEXT("화면 위젯 생성 실패 - StepID: %s, Class: %s"),
				*Step.StepID.ToString(), *Step.ScreenClass.ToString());
			FinishChapter(EMPFinishResult::Failed);
			return;
		}

		Running.Stop = FSimpleDelegate::CreateUObject(Screen, &UMPScreenWidget::StopScreen);
		RunningSteps.Add(MoveTemp(Running));

		Screen->StartScreen(FMPOnExecutionFinished::CreateUObject(this, &UMPChapterSubsystem::HandleStepFinished, StepIndex));
		break;
	}

	default:
		UE_LOG(LogMPChapter, Warning, TEXT("미구현 스텝 타입 - StepID: %s, Type: %s"),
			*Step.StepID.ToString(), *UEnum::GetValueAsString(Step.StepType));

		RunningSteps.Add(MoveTemp(Running));
		HandleStepFinished(EMPFinishResult::Skipped, StepIndex);
		break;
	}

	if (RunSerial != ChapterRunSerial || !IsChapterRunning())
	{
		return;		//스텝을 시작하는 중에 챕터가 끝났거나 다른 챕터가 시작됨
	}

	if (Policy == EMPStepAdvancePolicy::Immediately)
	{
		AdvanceFrom(StepIndex);		//자기는 RunningSteps에 남아 계속 실행
	}
}

void UMPChapterSubsystem::AdvanceFrom(int32 StepIndex)
{
	if (StepIndex != FlowIndex)
	{
		return;
	}

	FlowIndex = StepIndex + 1;

	if (FlowIndex >= CurrentChapterData->GetSteps().Num())
	{
		TryFinishChapter();
		return;
	}

	StartStep(FlowIndex);
}

void UMPChapterSubsystem::StopStepsWaitingFor(FName FinishedStepID)
{
	if (FinishedStepID.IsNone())
	{
		return;
	}

	const TArray<FMPStep>& Steps = CurrentChapterData->GetSteps();
	TArray<FMPRunningStep> StepsToStop;

	for (int32 Index = RunningSteps.Num() - 1; Index >= 0; --Index)
	{
		const FMPStep& Step = Steps[RunningSteps[Index].StepIndex];
		if (Step.StopCondition == EMPStepStopCondition::StopWhenStepFinishes && Step.StopAtStepID == FinishedStepID)
		{
			StepsToStop.Add(MoveTemp(RunningSteps[Index]));
			RunningSteps.RemoveAt(Index);		//먼저 빼야 멈출 때 오는 완료 신호가 무시됨
		}
	}

	for (FMPRunningStep& Running : StepsToStop)
	{
		UE_LOG(LogMPChapter, Log, TEXT("[Chapter] Step '%s' 멈춤 ('%s' 종료)"),
			*Steps[Running.StepIndex].StepID.ToString(), *FinishedStepID.ToString());
		Running.Stop.ExecuteIfBound();
	}
}

void UMPChapterSubsystem::TryFinishChapter()
{
	if (!IsValid(CurrentChapterData))
	{
		return;
	}

	const TArray<FMPStep>& Steps = CurrentChapterData->GetSteps();
	if (FlowIndex < Steps.Num())
	{
		return;		//흐름이 아직 마지막 스텝을 지나지 않음
	}

	const bool bWaitingForStep = RunningSteps.ContainsByPredicate([&Steps](const FMPRunningStep& Running)
	{
		const FMPStep& Step = Steps[Running.StepIndex];
		return Step.StopCondition == EMPStepStopCondition::RunToEnd && !Step.bLoop;		//스스로 끝나는 스텝은 기다림
	});

	if (!bWaitingForStep)
	{
		FinishChapter(EMPFinishResult::Completed);
	}
}

void UMPChapterSubsystem::FinishChapter(EMPFinishResult Result)
{
	if (!IsValid(CurrentChapterData))
	{
		return;
	}

	//콜백 안에서 곧바로 다음 StartChapter가 호출될 수 있으므로 먼저 로컬로 옮기고 비운다
	UMPChapterData* FinishedChapter = CurrentChapterData;
	TArray<FMPRunningStep> StepsToStop = MoveTemp(RunningSteps);
	RunningSteps.Reset();
	FMPOnExecutionFinished FinishCallback = MoveTemp(ChapterFinishedCallback);
	ChapterFinishedCallback.Unbind();
	CurrentChapterData = nullptr;
	FlowIndex = INDEX_NONE;

	for (FMPRunningStep& Running : StepsToStop)
	{
		Running.Stop.ExecuteIfBound();		//챕터가 비었으므로 이때 오는 완료 신호는 무시됨
	}
	StopBackgroundSound();

	for (ALevelSequenceActor* Kept : KeptSequenceActors)
	{
		if (IsValid(Kept))
		{
			Kept->Destroy();
		}
	}
	KeptSequenceActors.Reset();

	UE_LOG(LogMPChapter, Log, TEXT("[Chapter] '%s' Finished (Result: %s)"),
		*FinishedChapter->GetName(), *UEnum::GetValueAsString(Result));

	OnChapterFinished.Broadcast(FinishedChapter, Result);
	FinishCallback.ExecuteIfBound(Result);
}

void UMPChapterSubsystem::HandleStepFinished(EMPFinishResult Result, int32 StepIndex)
{
	const int32 RunningIndex = RunningSteps.IndexOfByPredicate([StepIndex](const FMPRunningStep& Running)
	{
		return Running.StepIndex == StepIndex;
	});

	if (RunningIndex == INDEX_NONE || !IsValid(CurrentChapterData))
	{
		UE_LOG(LogMPChapter, Verbose, TEXT("실행 중이 아닌 스텝의 완료 신호 무시 - StepIndex: %d"), StepIndex);
		return;
	}

	RunningSteps.RemoveAt(RunningIndex);

	const FMPStep& Step = CurrentChapterData->GetSteps()[StepIndex];

	if (Result == EMPFinishResult::Failed)
	{
		UE_LOG(LogMPChapter, Warning, TEXT("스텝 실패 - StepID: %s"), *Step.StepID.ToString());
		FinishChapter(EMPFinishResult::Failed);
		return;
	}

	StopStepsWaitingFor(Step.StepID);

	if (Step.AdvancePolicy == EMPStepAdvancePolicy::OnFinished && StepIndex == FlowIndex)
	{
		AdvanceFrom(StepIndex);
	}
	else
	{
		TryFinishChapter();		//흐름이 이미 끝에 있고, 이 스텝이 기다리던 마지막 스텝일 수 있음
	}
}
