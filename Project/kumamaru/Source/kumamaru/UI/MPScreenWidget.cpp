#include "MPScreenWidget.h"

void UMPScreenWidget::StartScreen(FMPOnExecutionFinished OnFinished)
{
	FinishCallback = MoveTemp(OnFinished);
	AddToViewport(1000);
}

void UMPScreenWidget::StopScreen()
{
	Finish(EMPFinishResult::Skipped);
}

void UMPScreenWidget::FinishScreen()
{
	Finish(EMPFinishResult::Completed);
}

void UMPScreenWidget::Finish(EMPFinishResult Result)
{
	if (!FinishCallback.IsBound())
	{
		return;		//이미 끝남 (버튼 연타 등)
	}

	FMPOnExecutionFinished Callback = MoveTemp(FinishCallback);
	FinishCallback.Unbind();
	RemoveFromParent();
	Callback.ExecuteIfBound(Result);
}

void UMPScreenWidget::NativeDestruct()
{
	FinishCallback.Unbind();		//맵 전환 등으로 사라질 때는 콜백 없음
	Super::NativeDestruct();
}
