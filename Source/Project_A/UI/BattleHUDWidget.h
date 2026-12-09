#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleDamageMeter.h"
#include "BattleHUDRichText.h"
#include "BattleHUDWidget.generated.h"

class UBattleHUDStyle;
class UBattleCursorWidget;
class UCanvasPanel;
class UBattleHUDWidget;
class AShopTransactionManager;
class ABattleUnitBase;
class USoundBase;
struct FUnitDefinition;
DECLARE_MULTICAST_DELEGATE_OneParam(FBattleUISoundRequested, USoundBase*);

enum class EBattleHUDRegion : uint8 { Inventory, Meter, Info, Shop, Tooltip, Result, Settings, StartCombat };
enum class EBattleHUDAction : uint8 { None, Buy, Reroll, Lock, Reward, CloseInfo, Item, Skill, Damage, StartCombat, Restart, AudioSettings, CloseAudioSettings, AudioVolume, ResetAudio, ReturnToTitle, PauseMenu };
struct FBattleHUDHit
{
    EBattleHUDRegion Region = EBattleHUDRegion::Shop;
    EBattleHUDAction Action = EBattleHUDAction::None;
    FSlateRect Rect;
    FString Key;
    FString Title;
    FString Detail;
    UTexture2D* Icon = nullptr;
    FName ItemId;
    int32 Index = 0;
    int32 Revision = 0;
    bool bEnabled = true;
};
struct FBattleUnitDetailCard
{
    bool bSkill=false;
    float TitleFontSize=17.f,BodyFontSize=15.f,HeaderHeight=50.f,IconSize=32.f;
    FMargin Padding;
    FString Title, Body;
    UTexture2D* Icon=nullptr;
    TArray<BattleHUDRichText::FLine> Lines;
    FSlateRect Rect;
};

// 작은 패널만 입력을 받는다. 화면 전체를 덮는 투명 위젯이 월드 클릭을 삼키지 않는다.
UCLASS()
class PROJECT_A_API UBattleHUDRegionWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<UBattleHUDWidget> Owner;
    EBattleHUDRegion Region = EBattleHUDRegion::Shop;
protected:
    virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
    virtual FReply NativeOnMouseMove(const FGeometry&, const FPointerEvent&) override;
    virtual void NativeOnMouseLeave(const FPointerEvent&) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent&) override;
    virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override;
    virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent&) override;
};

UCLASS()
class PROJECT_A_API UBattleHUDWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UBattleHUDWidget(const FObjectInitializer&);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battle UI") TObjectPtr<UBattleHUDStyle> Style = nullptr;
    FBattleUISoundRequested OnUISoundRequested;
    bool IsOverUI(FVector2D ViewportPoint) const;
    bool IsOverSaleArea(FVector2D ViewportPoint) const;
    bool FinishDragOverUI();
    bool IsItemDragActive() const { return !DraggingItem.IsNone(); }
    bool FinishItemDrag();
    void CancelItemDrag();
    bool IsAudioSettingsOpen() const{return bAudioSettingsOpen;}
    void SetAudioSettingsOpen(bool bOpen);
    void EndVolumeDrag();
    void SetFeedback(const FString& Message);
    int32 PaintRegion(EBattleHUDRegion, const FGeometry&, FSlateWindowElementList&, int32 Layer) const;
    FReply PointerMove(EBattleHUDRegion, const FPointerEvent&);
    FReply PointerDown(EBattleHUDRegion, const FPointerEvent&);
    FReply PointerUp(EBattleHUDRegion, const FPointerEvent&);
    FReply Wheel(EBattleHUDRegion, const FPointerEvent&);
    void PointerLeave(EBattleHUDRegion);
    AShopTransactionManager* GetTransactions() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry&, float) override;
private:
    UPROPERTY(Transient) TObjectPtr<UBattleCursorWidget> CursorWidget;
    friend class FNativeBattleHUDInteractionTest;
    friend class FUnitInfoHoverLayoutTest;
    TWeakObjectPtr<ABattleUnitBase> InfoHoverCandidate;
    float InfoHoverSeconds=0.f;
    FSlateRect InfoMainRect;
    TArray<FBattleUnitDetailCard> UnitDetailCards;
    void LayoutUnitInfo();
    void UpdateUnitHover(float Delta);
    void SetUnitHoverCandidate(ABattleUnitBase* Unit,float Delta);
    UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Canvas;
    UPROPERTY(Transient) TArray<TObjectPtr<UBattleHUDRegionWidget>> Panels;
    UPROPERTY(Transient) TArray<FBattleDamageEntry> DamageRows;
    mutable TArray<FBattleHUDHit> Hits;
    TWeakObjectPtr<ABattleUnitBase> LastInspected;
    FSlateRect RegionRects[8];
    bool RegionVisible[8] = {};
    bool bAudioSettingsOpen=false;
    TOptional<FBattleHUDHit> VolumeDragHit;
    void UpdateVolumeDrag();
    FVector2D RootSize = FVector2D(1920,1080);
    FVector2D DesignOrigin = FVector2D::ZeroVector;
    float DesignScale = 1.f;
    FVector2D MouseDesign = FVector2D::ZeroVector;
    bool bHasMouse = false;
    FString HoverKey;
    FString PressedKey;
    TOptional<FBattleHUDHit> PressedHit;
    FString TooltipTitle, TooltipDetail;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> TooltipIcon = nullptr;
    float RefreshSeconds = 0.f;
    int32 InventoryPage = 0, MeterScroll = 0;
    FName DraggingItem;
    FVector2D ItemDragStart = FVector2D::ZeroVector;
    bool bItemDragMoved = false;
    int32 ItemDragRound = 0;
    TWeakObjectPtr<AShopTransactionManager> ItemDragManager;
    bool BeginItemDrag(FName ItemId);
    void UpdateItemDrag();
    bool ApplyItemDrop(ABattleUnitBase* Target);
    FVector2D ScreenToDesign(FVector2D Point) const;
    FVector2D AbsoluteToDesign(FVector2D Point) const;
    void Layout();
    void UpdateHover();
    void PlayUISound(USoundBase* Sound);
    void Execute(const FBattleHUDHit&);
    void AddHit(FBattleHUDHit Hit) const;
    const FUnitDefinition* FindDefinition(FName UnitId) const;
    int32 PaintStartCombat(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintInventory(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintMeter(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintInfo(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintShop(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintTooltip(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintResult(const FGeometry&, FSlateWindowElementList&, int32) const;
    int32 PaintAudioSettings(const FGeometry&, FSlateWindowElementList&, int32) const;
};
