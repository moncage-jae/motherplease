#include "MPChapterData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "MPChapterData"

EDataValidationResult UMPChapterData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	auto AddError = [&Context, &Result](const FText& Message)
	{
		Context.AddError(Message);
		Result = EDataValidationResult::Invalid;
	};

	if (Steps.IsEmpty())
	{
		AddError(LOCTEXT("StepsEmpty", "챕터에 Step이 하나도 없습니다."));
		return Result;
	}

	const int32 FirstDialogueStep = Steps.IndexOfByPredicate([](const FMPStep& Step)
	{
		return Step.StepType == EMPStepType::DialogueBlock;
	});

	if (!DialogueData && FirstDialogueStep != INDEX_NONE)
	{
		AddError(FText::Format(
			LOCTEXT("DialogueDataMissing", "DialogueBlock 스텝이 있지만 DialogueData가 비어 있습니다. (첫 스텝: Step {0}, StepID: {1})"),
			FirstDialogueStep, FText::FromName(Steps[FirstDialogueStep].StepID)));
	}

	TMap<FName, int32> FirstIndexByStepID;		//StepID는 추후 체크포인트 재개 키로 사용

	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		const FMPStep& Step = Steps[Index];
		const FText StepIDText = FText::FromName(Step.StepID);

		if (Step.StepID.IsNone())
		{
			AddError(FText::Format(LOCTEXT("StepIDNone", "Step {0}: StepID가 None입니다."), Index));
		}
		else if (const int32* FirstIndex = FirstIndexByStepID.Find(Step.StepID))
		{
			AddError(FText::Format(
				LOCTEXT("StepIDDuplicate", "Step {0}: StepID '{1}'가 Step {2}와 중복됩니다."),
				Index, StepIDText, *FirstIndex));
		}
		else
		{
			FirstIndexByStepID.Add(Step.StepID, Index);
		}

		if (Step.bLoop && Step.AdvancePolicy == EMPStepAdvancePolicy::OnFinished)
		{
			AddError(FText::Format(
				LOCTEXT("LoopOnFinished", "Step {0} (StepID: {1}): 반복(bLoop) 스텝은 끝나지 않으므로 AdvancePolicy가 OnFinished이면 챕터가 멈춥니다."),
				Index, StepIDText));
		}

		if (Step.AdvancePolicy == EMPStepAdvancePolicy::OnSignal && Step.AdvanceSignal.IsNone())
		{
			AddError(FText::Format(
				LOCTEXT("AdvanceSignalNone", "Step {0} (StepID: {1}): AdvancePolicy가 OnSignal인데 AdvanceSignal이 None입니다."),
				Index, StepIDText));
		}

		if (Step.bLoop && Step.StopCondition == EMPStepStopCondition::RunToEnd)
		{
			Context.AddWarning(FText::Format(
				LOCTEXT("LoopRunsToChapterEnd", "Step {0} (StepID: {1}): 반복 스텝이 RunToEnd라 챕터가 끝날 때까지 멈추지 않습니다. 의도했다면 StopAtChapterEnd로 지정하세요."),
				Index, StepIDText));
		}

		switch (Step.StepType)
		{
		case EMPStepType::DialogueBlock:
			if (Step.DialogueBlockID.IsNone())
			{
				AddError(FText::Format(
					LOCTEXT("DialogueBlockIDNone", "Step {0} (StepID: {1}): DialogueBlockID가 None입니다."),
					Index, StepIDText));
			}
			else if (DialogueData && !DialogueData->FindBlock(Step.DialogueBlockID))
			{
				AddError(FText::Format(
					LOCTEXT("DialogueBlockNotFound", "Step {0} (StepID: {1}): DialogueBlockID '{2}'가 DialogueData '{3}'에 없습니다."),
					Index, StepIDText, FText::FromName(Step.DialogueBlockID), FText::FromString(DialogueData->GetName())));
			}
			break;

		case EMPStepType::Sequence:
			if (Step.SequenceAsset.IsNull())
			{
				AddError(FText::Format(
					LOCTEXT("SequenceAssetEmpty", "Step {0} (StepID: {1}): SequenceAsset이 비어 있습니다."),
					Index, StepIDText));
			}
			break;

		case EMPStepType::MiniGame:
			if (Step.MiniGameClass.IsNull())
			{
				AddError(FText::Format(
					LOCTEXT("MiniGameClassEmpty", "Step {0} (StepID: {1}): MiniGameClass가 비어 있습니다."),
					Index, StepIDText));
			}
			break;

		case EMPStepType::Screen:
			if (Step.ScreenClass.IsNull())
			{
				AddError(FText::Format(
					LOCTEXT("ScreenClassEmpty", "Step {0} (StepID: {1}): ScreenClass가 비어 있습니다."),
					Index, StepIDText));
			}
			break;
		}
	}

	//뒤쪽 스텝을 가리키는지 알려면 StepID 표가 다 채워진 뒤에 검사해야 함
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		const FMPStep& Step = Steps[Index];
		if (Step.StopCondition != EMPStepStopCondition::StopWhenStepFinishes)
		{
			continue;
		}

		const FText StepIDText = FText::FromName(Step.StepID);
		const int32* TargetIndex = FirstIndexByStepID.Find(Step.StopAtStepID);

		if (!TargetIndex)
		{
			AddError(FText::Format(
				LOCTEXT("StopAtStepNotFound", "Step {0} (StepID: {1}): StopAtStepID '{2}'인 스텝이 없습니다."),
				Index, StepIDText, FText::FromName(Step.StopAtStepID)));
		}
		else if (*TargetIndex <= Index)
		{
			AddError(FText::Format(
				LOCTEXT("StopAtStepNotAfter", "Step {0} (StepID: {1}): StopAtStepID '{2}'(Step {3})는 이 스텝보다 뒤에 있어야 합니다."),
				Index, StepIDText, FText::FromName(Step.StopAtStepID), *TargetIndex));
		}
	}

	//체크포인트에서 이어하면 그 전에 시작해 뒤에서 도는 스텝은 다시 켜지지 않으므로,
	//그런 스텝이 돌 수 있는 구간 안에는 체크포인트를 둘 수 없다
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		const FMPStep& Step = Steps[Index];
		if (Step.AdvancePolicy == EMPStepAdvancePolicy::OnFinished)
		{
			continue;		//흐름이 이 스텝이 끝나길 기다리므로 뒤로 이어지지 않음
		}

		int32 SpanEnd = INDEX_NONE;		//이 스텝이 돌 수 있는 마지막 스텝 (포함)
		if (Step.StopCondition == EMPStepStopCondition::StopWhenStepFinishes)
		{
			if (const int32* TargetIndex = FirstIndexByStepID.Find(Step.StopAtStepID))
			{
				SpanEnd = *TargetIndex;		//대상 스텝이 끝날 때 멈추므로 대상 스텝까지 포함
			}
		}
		else if (Step.bLoop || Step.StopCondition == EMPStepStopCondition::StopAtChapterEnd)
		{
			SpanEnd = Steps.Num() - 1;
		}
		//RunToEnd는 언제 끝날지 알 수 없어 저장 시점에 확인 (P4-20)

		for (int32 Inner = Index + 1; Inner <= SpanEnd; ++Inner)
		{
			if (Steps[Inner].bIsCheckpoint)
			{
				AddError(FText::Format(
					LOCTEXT("CheckpointInBackgroundSpan", "Step {0} (StepID: {1}): 체크포인트가 Step {2} (StepID: {3})가 뒤에서 도는 구간(Step {4}까지) 안에 있습니다. 여기서 이어하면 그 스텝이 다시 켜지지 않습니다."),
					Inner, FText::FromName(Steps[Inner].StepID), Index, FText::FromName(Step.StepID), SpanEnd));
			}
		}
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE

#endif
