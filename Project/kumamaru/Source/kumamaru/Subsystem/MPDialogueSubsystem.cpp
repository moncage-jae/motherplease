#include "MPDialogueSubsystem.h"
#include "../Input/MPInputContextSubsystem.h"
#include "../Input/MPInputSettings.h"
#include "InputMappingContext.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPDialogue, Log, All);

bool UMPDialogueSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMPDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InputContextSubsystem = Collection.InitializeDependency<UMPInputContextSubsystem>();
	if (!IsValid(InputContextSubsystem))
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("InputContext 서브시스템 의존성 초기화 실패"));
	}
}

void UMPDialogueSubsystem::Deinitialize()
{
	PendingFinishCallback.Unbind();		//월드 정리 중에는 다른 서브시스템의 콜백을 부르지 않음
	ResetPlaybackState();				//타이머 Clear, IMC Pop 포함
	InputContextSubsystem = nullptr;

	Super::Deinitialize();
}

void UMPDialogueSubsystem::AdvanceDialogue()
{
	if (!bIsPlaying)
	{
		return;
	}

	const FMPDialogueLine* Line = GetCurrentLine();
	if (!Line)
	{
		return;
	}

	if (Line->AdvanceMode != EMPDialogueAdvanceMode::WaitForInput)
	{
		UE_LOG(LogMPDialogue, Verbose, TEXT("입력 무시 - WaitForInput 줄이 아님 (LineIndex: %d)"), CurrentLineIndex);
		return;
	}

	if (!bLineDisplayed)
	{
		RequestRevealAll();		//타이핑 중 → 전체 표시
		return;
	}

	GoToNextLine();				//표시 완료 → 다음 줄
}

void UMPDialogueSubsystem::RequestRevealAll()
{
	if (!bIsPlaying || bLineDisplayed)
	{
		return;
	}

	if (OnRevealAllRequested.IsBound())
	{
		OnRevealAllRequested.Broadcast(CurrentLineIndex);
	}
	else
	{
		NotifyLineDisplayed(CurrentLineIndex);		//위젯이 없어도 진행이 멈추지 않게
	}
}

void UMPDialogueSubsystem::PushDialogueContext()
{
	if (!IsValid(InputContextSubsystem))
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("InputContext 서브시스템이 없어 대사 IMC를 Push하지 못함"));
		return;
	}

	const UMPInputSettings* Settings = GetDefault<UMPInputSettings>();
	UInputMappingContext* Context = Settings->DialogueContext.LoadSynchronous();
	if (!Context)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("MP Input 설정의 DialogueContext가 비어있음 - 입력 없이 재생"));
		return;
	}

	InputContextSubsystem->PushContext(this, Context, Settings->DialogueContextPriority, true);
}

void UMPDialogueSubsystem::SetDialogueData(const UMPDialogueData* NewData)
{
	if (bIsPlaying)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("대사 재생 중에는 대사 데이터를 바꿀 수 없음"));
		return;
	}

	DialogueData = NewData;
}

bool UMPDialogueSubsystem::PlayDialogueBlock(FName BlockID, FMPOnExecutionFinished OnFinished)
{
	if (bIsPlaying)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("현재 진행중인 Block이 있음"));
		return false;
	}

	if (BlockID.IsNone())
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("BlockID가 비어있음"));
		return false;
	}

	if (!IsValid(DialogueData))
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("대사 데이터가 등록되지 않음"));
		return false;
	}

	const FMPDialogueBlock* Block = DialogueData->FindBlock(BlockID);
	if (!Block || Block->Lines.IsEmpty())
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("현재 Block의 데이터가 비어있음"));
		return false;
	}

	CurrentBlockID = BlockID;
	CurrentLineIndex = 0;
	bIsPlaying = true;
	PendingFinishCallback = MoveTemp(OnFinished);	//재생 시작에 성공했을 때만 보관

	PushDialogueContext();		//대사 중에는 IMC_Dialogue를 Exclusive로

	StartCurrentLine();

	return true;
}

void UMPDialogueSubsystem::NotifyLineDisplayed(int32 LineIndex)
{
	const FMPDialogueLine* Line = GetCurrentLine();

	if (!Line || CurrentLineIndex != LineIndex)
	{
		return;
	}

	if (bLineDisplayed)
	{
		return;
	}

	bLineDisplayed = true;

	switch (Line->AdvanceMode)
	{
	case EMPDialogueAdvanceMode::WaitForInput:
		//입력이 올때까지 대기
		break;

	case EMPDialogueAdvanceMode::Auto:
		GetWorld()->GetTimerManager().SetTimer(
			AutoAdvanceTimerHandle,
			this,
			&UMPDialogueSubsystem::GoToNextLine,
			Line->DelaySeconds,
			false
		);

		break;

	case EMPDialogueAdvanceMode::WaitForEvent:
		//이벤트 종료까지 대기
		break;
	}

}

const FMPDialogueLine* UMPDialogueSubsystem::GetCurrentLine() const
{
	if (CurrentBlockID.IsNone() || !IsValid(DialogueData))
	{
		return nullptr;
	}

	const FMPDialogueBlock* Block = DialogueData->FindBlock(CurrentBlockID);

	if (Block == nullptr || !Block->Lines.IsValidIndex(CurrentLineIndex))
	{
		return nullptr;
	}

	return &Block->Lines[CurrentLineIndex];

}

void UMPDialogueSubsystem::StartCurrentLine()
{
	const FMPDialogueLine* Line = GetCurrentLine();

	if (!Line)
	{
		FinishBlock(EMPFinishResult::Failed);		//멈춤 방지
		return;
	}

	bLineDisplayed = false;
	OnLineStarted.Broadcast(Line->SpeakerName, Line->DialogueText, CurrentLineIndex);

}

void UMPDialogueSubsystem::GoToNextLine()
{
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);

	++CurrentLineIndex;

	if (GetCurrentLine())
	{
		StartCurrentLine();
	}
	else
	{
		FinishBlock(EMPFinishResult::Completed);
	}

}

void UMPDialogueSubsystem::FinishBlock(EMPFinishResult Result)
{
	const FName FinishedBlockID = CurrentBlockID;

	//콜백 안에서 곧바로 다음 PlayDialogueBlock이 호출될 수 있으므로 먼저 로컬로 옮기고 비운다
	FMPOnExecutionFinished FinishCallback = MoveTemp(PendingFinishCallback);
	PendingFinishCallback.Unbind();

	ResetPlaybackState();

	//UI 표시용 알림
	OnBlockFinished.Broadcast(FinishedBlockID, Result);

	//요청자에게 완료 보고
	FinishCallback.ExecuteIfBound(Result);
}

void UMPDialogueSubsystem::ResetPlaybackState()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	bIsPlaying = false;
	bLineDisplayed = false;
	CurrentBlockID = NAME_None;
	CurrentLineIndex = 0;

	if (IsValid(InputContextSubsystem))
	{
		InputContextSubsystem->PopContext(this);	//콜백보다 먼저 Pop → 다음 블록의 Push가 뒤에 옴
	}
}
