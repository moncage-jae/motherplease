#include "UI/MPEyeDragWidget.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPEyeDrag, Log, All);

void UMPEyeDragWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);	//화면 어디를 눌러도 이벤트를 받아야 함 (잡기 원 밖이면 Unhandled로 게임에 넘김)

	for (UImage* Vignette : { VignetteLeft.Get(), VignetteRight.Get(), VignetteTop.Get(), VignetteBottom.Get() })
	{
		if (Vignette)
		{
			Vignette->SetRenderOpacity(0.f);
		}
	}
}

float UMPEyeDragWidget::GetMaxDist() const
{
	return GetCachedGeometry().GetLocalSize().Y * MaxDragScreenPct;
}

FVector2D UMPEyeDragWidget::GetDragDirection() const
{
	if (!bGrabbed || DragOffset.Size() < GetMaxDist() * DeadZonePct)
	{
		return FVector2D::ZeroVector;
	}

	if (DirMode == EMPDragDirMode::Analog)
	{
		return DragOffset.GetSafeNormal();
	}

	const float Step = DirMode == EMPDragDirMode::EightWay ? 45.f : 90.f;
	const float Radians = FMath::DegreesToRadians(FMath::GridSnap(FMath::RadiansToDegrees(FMath::Atan2(DragOffset.Y, DragOffset.X)), Step));
	return FVector2D(FMath::Cos(Radians), FMath::Sin(Radians));
}

void UMPEyeDragWidget::ForceRelease()
{
	bGrabbed = false;
	GrabPointerIndex = INDEX_NONE;
	DragOffset = FVector2D::ZeroVector;		//마우스 캡처는 버튼을 뗄 때 HandleRelease에서 풂
}

void UMPEyeDragWidget::SetGrabBlocked(bool bInBlocked)
{
	bBlocked = bInBlocked;
	SetVisibility(bBlocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
}

FReply UMPEyeDragWidget::HandlePress(const FGeometry& InGeometry, const FPointerEvent& InEvent)
{
	const FVector2D Local = InGeometry.AbsoluteToLocal(InEvent.GetScreenSpacePosition());
	//잡기 원 중심 = 실제로 그려진 눈 그림의 중앙
	const FVector2D EyeCenter = InGeometry.AbsoluteToLocal(
		EyeBack->GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5f)));
	const float OffCenter = FVector2D::Distance(EyeCenter, InGeometry.GetLocalSize() * 0.5f);
	if (OffCenter > 5.f)
	{
		UE_LOG(LogMPEyeDrag, Warning, TEXT("[Eye] 눈 그림이 화면 중앙(조준점)에서 %.1f 벗어남 - WBP에서 앵커/위치를 중앙으로"), OffCenter);
	}

	const FVector2D FromCenter = Local - EyeCenter;
	if (bBlocked || bGrabbed || FromCenter.Size() > GetMaxDist() * GrabRadiusRatio)
	{
		return FReply::Unhandled();		//잡기 원 밖 → 무시 (화면 드래그 시점 이동 없음)
	}

	bGrabbed = true;
	GrabPointerIndex = InEvent.GetPointerIndex();
	DragStart = Local;
	DragOffset = FVector2D::ZeroVector;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UMPEyeDragWidget::HandleMove(const FGeometry& InGeometry, const FPointerEvent& InEvent)
{
	if (!bGrabbed || InEvent.GetPointerIndex() != GrabPointerIndex)
	{
		return FReply::Unhandled();
	}

	FVector2D Offset = InGeometry.AbsoluteToLocal(InEvent.GetScreenSpacePosition()) - DragStart;
	const float RadiusX = GetMaxDist();
	const float RadiusY = RadiusX * VerticalRangePct;
	const float K = FMath::Square(Offset.X / RadiusX) + FMath::Square(Offset.Y / RadiusY);
	if (K > 1.f)
	{
		Offset /= FMath::Sqrt(K);		//타원 밖으로 못 나감
	}
	DragOffset = Offset;
	return FReply::Handled();
}

FReply UMPEyeDragWidget::HandleRelease(const FPointerEvent& InEvent)
{
	if (bGrabbed && InEvent.GetPointerIndex() == GrabPointerIndex)
	{
		ForceRelease();		//관성 없이 바로 멈춤
	}
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply UMPEyeDragWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? HandlePress(InGeometry, InMouseEvent) : FReply::Unhandled();
}

FReply UMPEyeDragWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return HandleMove(InGeometry, InMouseEvent);
}

FReply UMPEyeDragWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? HandleRelease(InMouseEvent) : FReply::Unhandled();
}

FReply UMPEyeDragWidget::NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	return HandlePress(InGeometry, InGestureEvent);
}

FReply UMPEyeDragWidget::NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	return HandleMove(InGeometry, InGestureEvent);
}

FReply UMPEyeDragWidget::NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	return HandleRelease(InGestureEvent);
}

void UMPEyeDragWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const float MaxDist = GetMaxDist();

	//잡으면 눈이 0→7로 뜸. 놓으면 빨콩이 중앙으로 돌아온 다음 7→0으로 감김
	PupilOffset = bGrabbed
		? DragOffset * 0.5f
		: FMath::Vector2DInterpConstantTo(PupilOffset, FVector2D::ZeroVector, InDeltaTime, MaxDist * 0.5f / PupilReturnTime);
	const float LastFrame = float(SheetFrameCount - 1);
	const float TargetFrame = bGrabbed ? LastFrame : (PupilOffset.IsNearlyZero() ? 0.f : EyeFrame);
	EyeFrame = FMath::FInterpConstantTo(EyeFrame, TargetFrame, InDeltaTime, FramesPerSecond);
	const int32 Frame = FMath::Clamp(FMath::RoundToInt(EyeFrame), 0, SheetFrameCount - 1);

	//크기: 프레임 폭 = 최대거리 × 1.9 × 1.3 (높이는 띠 한 칸 비율), 빨콩 = 최대거리 × 0.55
	const float FrameWidth = MaxDist * 1.9f * 1.3f;
	SetSheetFrame(EyeBack, EyeBackSheet, Frame, FrameWidth);
	SetSheetFrame(EyeFront, EyeFrontSheet, Frame, FrameWidth);
	Pupil->SetDesiredSizeOverride(FVector2D(MaxDist * 0.55f));

	const float FrameScale = PupilFrameScale.IsValidIndex(Frame) ? PupilFrameScale[Frame] : 1.f;
	Pupil->SetRenderTranslation(PupilOffset * FrameScale);

	//Idle(안 잡고 눈 감김)일 때만 두근거림
	HeartbeatTime += InDeltaTime;
	const bool bIdle = !bGrabbed && Frame == 0;
	const float Beat = bHeartbeat && bIdle ? 1.f + 0.05f * FMath::Max(0.f, FMath::Sin(HeartbeatTime * 2.f * PI)) : 1.f;
	Pupil->SetRenderScale(FVector2D(Beat));

	const FVector2D Dir = GetDragDirection();
	UpdateVignette(VignetteLeft, FVector2D(-1.f, 0.f), Dir, InDeltaTime);
	UpdateVignette(VignetteRight, FVector2D(1.f, 0.f), Dir, InDeltaTime);
	UpdateVignette(VignetteTop, FVector2D(0.f, -1.f), Dir, InDeltaTime);
	UpdateVignette(VignetteBottom, FVector2D(0.f, 1.f), Dir, InDeltaTime);
}

void UMPEyeDragWidget::SetSheetFrame(UImage* Image, UTexture2D* Sheet, int32 Frame, float Width) const
{
	if (!Image || !Sheet)
	{
		return;
	}

	const float CellWidth = Sheet->GetSizeX() / float(SheetFrameCount);
	FSlateBrush Brush = Image->GetBrush();
	Brush.SetResourceObject(Sheet);
	Brush.SetUVRegion(FBox2f(FVector2f(float(Frame) / SheetFrameCount, 0.f), FVector2f(float(Frame + 1) / SheetFrameCount, 1.f)));
	Brush.SetImageSize(FVector2D(Width, Width * Sheet->GetSizeY() / FMath::Max(1.f, CellWidth)));
	Image->SetBrush(Brush);		//값이 같으면 UImage가 무시함
}

void UMPEyeDragWidget::UpdateVignette(UImage* Image, const FVector2D& EdgeDir, const FVector2D& Dir, float DeltaTime) const
{
	if (!Image)
	{
		return;
	}

	const float Target = FMath::Max(0.f, FVector2D::DotProduct(Dir, EdgeDir)) * VignetteMaxOpacity;
	const float Current = Image->GetRenderOpacity();
	const float FadeTime = Target > Current ? VignetteFadeInTime : VignetteFadeOutTime;
	Image->SetRenderOpacity(FMath::FInterpConstantTo(Current, Target, DeltaTime, VignetteMaxOpacity / FadeTime));
}
