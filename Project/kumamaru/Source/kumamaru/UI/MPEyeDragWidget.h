#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MPEyeDragWidget.generated.h"

class UImage;
class UTexture2D;

UENUM(BlueprintType)
enum class EMPDragDirMode : uint8
{
    Analog,
    EightWay,
    FourWay
};

//화면 중앙 눈 UI (= 조준점). 빨콩을 끈 방향을 미니게임에 알려줌. 화면 좌표: +X 오른쪽, +Y 아래
//BP 배치: 화면 전체를 덮는 루트 + 중앙 정렬(Alignment 0.5) 이미지 EyeBack → Pupil → EyeFront 순서, 가장자리에 Vignette 4장(색·두께는 BP에서)
UCLASS(Abstract, Blueprintable)
class KUMAMARU_API UMPEyeDragWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    FVector2D GetDragDirection() const;     //단위벡터. 안 잡았거나 데드존 안이면 0
    void ForceRelease();
    void SetGrabBlocked(bool bInBlocked);   //막히면 HitTestInvisible이라 대사 클릭이 통과함

protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
    virtual FReply NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
    virtual FReply NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> EyeBack;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> Pupil;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> EyeFront;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> VignetteLeft;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> VignetteRight;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> VignetteTop;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> VignetteBottom;

    UPROPERTY(EditAnywhere, Category = "Eye|Art")
    TObjectPtr<UTexture2D> EyeBackSheet;    //가로 띠, 같은 간격 칸: 0(감음) → 7(뜸)

    UPROPERTY(EditAnywhere, Category = "Eye|Art")
    TObjectPtr<UTexture2D> EyeFrontSheet;   //가로 띠, 눈꺼풀 (아몬드 구멍이 투명)

    UPROPERTY(EditAnywhere, Category = "Eye|Art", meta = (ClampMin = "1"))
    int32 SheetFrameCount = 8;

    UPROPERTY(EditAnywhere, Category = "Eye|Art")
    TArray<float> PupilFrameScale = { 0.f, 0.f, 0.f, 0.f, 0.66f, 0.92f, 1.f, 1.f };    //아트가 바뀌면 다시 잼

    UPROPERTY(EditAnywhere, Category = "Eye|Drag", meta = (ClampMin = "0.01"))
    float MaxDragScreenPct = 0.061f;        //좌우 최대거리 (화면 높이 비율). 1080p에서 프레임 약 164px [TBD]

    UPROPERTY(EditAnywhere, Category = "Eye|Drag", meta = (ClampMin = "0.01", ClampMax = "1.0"))
    float VerticalRangePct = 0.68f;         //상하 반지름 = 최대거리 × 이 값 [TBD]

    UPROPERTY(EditAnywhere, Category = "Eye|Drag", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DeadZonePct = 0.15f;              //최대거리 대비 [TBD]

    UPROPERTY(EditAnywhere, Category = "Eye|Drag", meta = (ClampMin = "0.01"))
    float GrabRadiusRatio = 0.42f;          //잡기 원 반지름 = 최대거리 × 이 값

    UPROPERTY(EditAnywhere, Category = "Eye|Drag")
    EMPDragDirMode DirMode = EMPDragDirMode::Analog;

    UPROPERTY(EditAnywhere, Category = "Eye|Anim", meta = (ClampMin = "1.0"))
    float FramesPerSecond = 45.f;           //7프레임 ≈ 0.15초

    UPROPERTY(EditAnywhere, Category = "Eye|Anim", meta = (ClampMin = "0.01"))
    float PupilReturnTime = 0.15f;

    UPROPERTY(EditAnywhere, Category = "Eye|Anim")
    bool bHeartbeat = true;                 //[TBD]

    UPROPERTY(EditAnywhere, Category = "Eye|Vignette", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float VignetteMaxOpacity = 0.5f;        //[TBD]

    UPROPERTY(EditAnywhere, Category = "Eye|Vignette", meta = (ClampMin = "0.01"))
    float VignetteFadeInTime = 0.1f;        //[TBD]

    UPROPERTY(EditAnywhere, Category = "Eye|Vignette", meta = (ClampMin = "0.01"))
    float VignetteFadeOutTime = 0.2f;       //[TBD]

private:
    bool bGrabbed = false;
    bool bBlocked = false;
    int32 GrabPointerIndex = INDEX_NONE;    //멀티터치에서 잡은 손가락만 따라감
    FVector2D DragStart = FVector2D::ZeroVector;
    FVector2D DragOffset = FVector2D::ZeroVector;   //입력 (타원 안으로 제한)
    FVector2D PupilOffset = FVector2D::ZeroVector;  //화면 표시 = 입력 × 0.5 (프레임 배율은 그릴 때 곱함)
    float EyeFrame = 0.f;
    float HeartbeatTime = 0.f;

    float GetMaxDist() const;
    FReply HandlePress(const FGeometry& InGeometry, const FPointerEvent& InEvent);
    FReply HandleMove(const FGeometry& InGeometry, const FPointerEvent& InEvent);
    FReply HandleRelease(const FPointerEvent& InEvent);
    void SetSheetFrame(UImage* Image, UTexture2D* Sheet, int32 Frame, float Width) const;    //띠에서 Frame 번째 칸만 보여줌
    void UpdateVignette(UImage* Image, const FVector2D& EdgeDir, const FVector2D& Dir, float DeltaTime) const;
};
