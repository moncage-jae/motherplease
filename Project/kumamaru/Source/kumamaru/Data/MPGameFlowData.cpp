#include "MPGameFlowData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "MPGameFlowData"

EDataValidationResult UMPGameFlowData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	if (Chapters.IsEmpty())
	{
		Context.AddError(LOCTEXT("ChaptersEmpty", "Chapters가 비어 있습니다."));
		return EDataValidationResult::Invalid;
	}

	for (int32 Index = 0; Index < Chapters.Num(); ++Index)
	{
		if (Chapters[Index].Chapter.IsNull())
		{
			Context.AddError(FText::Format(LOCTEXT("ChapterNull", "Chapter {0}: Chapter가 비어 있습니다."), Index));
			Result = EDataValidationResult::Invalid;
		}

		if (Chapters[Index].Map.IsNull())
		{
			Context.AddError(FText::Format(LOCTEXT("MapNull", "Chapter {0}: Map이 비어 있습니다."), Index));
			Result = EDataValidationResult::Invalid;
		}
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE

#endif
