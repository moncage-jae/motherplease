#include "MPChapterSubsystem.h"
#include "MPDialogueSubsystem.h"
#include "Engine/World.h"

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
	bIsStepRunning = false;
	CurrentStepIndex = INDEX_NONE;
	CurrentChapterData = nullptr;
	DialogueSubsystem = nullptr;

	Super::Deinitialize();
}

void UMPChapterSubsystem::StartChapter(UMPChapterData* ChapterData)
{
	if (!IsValid(ChapterData)|| ChapterData->GetSteps().IsEmpty())
	{
		return;
	}

	if (IsValid(CurrentChapterData))		//실행중인 챕터가 있는지 확인
	{
		return;
	}

	const UMPDialogueData* DialogueData = ChapterData->GetDialogueData();

	if (!IsValid(DialogueData) || !IsValid(DialogueSubsystem))
	{
		return;
	}

	if (DialogueSubsystem->IsDialoguePlaying())
	{
		return;
	}

	DialogueSubsystem->SetDialogueData(DialogueData);

	CurrentChapterData = ChapterData;
	CurrentStepIndex = 0;

	StartCurrentStep();
}

void UMPChapterSubsystem::StartCurrentStep()
{
	if (!IsValid(CurrentChapterData)|| CurrentChapterData->GetSteps().IsEmpty())		//챕터데이터 유효성 확인
	{
		FinishChapter(EMPFinishResult::Failed);
		return;
	}

	const TArray<FMPStep>& Steps = CurrentChapterData->GetSteps();

	if (!Steps.IsValidIndex(CurrentStepIndex))
	{
		FinishChapter(EMPFinishResult::Failed);
		return;
	}

	const FMPStep& CurrentStep = Steps[CurrentStepIndex];

	switch (CurrentStep.StepType)
	{
	case EMPStepType::DialogueBlock:
	{
		if (!IsValid(DialogueSubsystem))
		{
			UE_LOG(LogMPChapter, Warning, TEXT("현재 다이얼로그 서브시스템이 유효하지 않음"));
			FinishChapter(EMPFinishResult::Failed);
			return;
		}

		bIsStepRunning = true;

		if (!DialogueSubsystem->PlayDialogueBlock(CurrentStep.DialogueBlockID,
			FMPOnExecutionFinished::CreateUObject(this, &UMPChapterSubsystem::HandleStepFinished, CurrentStepIndex)))
		{
			UE_LOG(LogMPChapter, Warning, TEXT("다이얼로그 재생에 실패함"));
			FinishChapter(EMPFinishResult::Failed);
			return;
		}
		break;
	}

	case EMPStepType::MiniGame:
	case EMPStepType::Sequence:
	default:
		UE_LOG(LogMPChapter, Warning, TEXT("미구현 스텝 타입 - StepID: %s, Type: %s"),
			*CurrentStep.StepID.ToString(), *UEnum::GetValueAsString(CurrentStep.StepType));

		bIsStepRunning = true;		//오래된 콜백 검사를 통과하도록 먼저 켬
		HandleStepFinished(EMPFinishResult::Skipped, CurrentStepIndex);
		break;
	}

}

void UMPChapterSubsystem::FinishChapter(EMPFinishResult Result)
{
	bIsStepRunning = false;
	CurrentStepIndex = INDEX_NONE;
	CurrentChapterData = nullptr;

	//게임인스턴스 생성 후 구독 알림으로 변경 그전까지는 로그로
	UE_LOG(LogMPChapter, Log, TEXT("[Chapter] Finished (Result: %s)"), *UEnum::GetValueAsString(Result));
}

void UMPChapterSubsystem::HandleStepFinished(EMPFinishResult Result, int32 StepIndex)
{
	if (!bIsStepRunning || StepIndex != CurrentStepIndex)
	{
		UE_LOG(LogMPChapter, Warning, TEXT("오래된 스텝 완료 신호 무시 - StepIndex: %d, CurrentStepIndex: %d"),
			StepIndex, CurrentStepIndex);
		return;
	}

	if (!IsValid(CurrentChapterData))
	{
		FinishChapter(EMPFinishResult::Failed);
		return;
	}

	bIsStepRunning = false;

	switch (Result)
	{
	case EMPFinishResult::Failed:
		FinishChapter(EMPFinishResult::Failed);
		return;

	case EMPFinishResult::Completed:
	case EMPFinishResult::Skipped:
		++CurrentStepIndex;
		if (CurrentStepIndex >= CurrentChapterData->GetSteps().Num())
		{
			FinishChapter(EMPFinishResult::Completed);
		}
		else
		{
			StartCurrentStep();
		}
		return;
	}
}
