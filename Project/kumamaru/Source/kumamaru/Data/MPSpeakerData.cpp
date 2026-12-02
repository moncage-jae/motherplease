#include "MPSpeakerData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "MPSpeakerData"

EDataValidationResult UMPSpeakerData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	for (const TPair<FName, FText>& Pair : Speakers)
	{
		if (Pair.Key.IsNone())
		{
			Context.AddError(LOCTEXT("SpeakerIDNone", "SpeakerID가 None인 항목이 있습니다."));
			Result = EDataValidationResult::Invalid;
		}

		if (!Pair.Value.IsFromStringTable())
		{
			Context.AddError(FText::Format(
				LOCTEXT("SpeakerNameNotStringTable", "SpeakerID '{0}': 이름이 String Table을 가리키지 않습니다."),
				FText::FromName(Pair.Key)));
			Result = EDataValidationResult::Invalid;
		}
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE

#endif
