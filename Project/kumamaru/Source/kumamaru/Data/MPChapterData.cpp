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
			if (Step.MiniGameID.IsNone())
			{
				AddError(FText::Format(
					LOCTEXT("MiniGameIDNone", "Step {0} (StepID: {1}): MiniGameID가 None입니다."),
					Index, StepIDText));
			}
			//TODO: MiniGame Registry 구현 후 등록 여부 검사
			break;
		}
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE

#endif
