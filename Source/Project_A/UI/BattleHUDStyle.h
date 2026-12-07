#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "BattleHUDFontSizes.h"
#include "Layout/Margin.h"
#include "BattleHUDStyle.generated.h"

class UTexture2D;
class USoundBase;

// Data Asset을 만들고 컨트롤러의 Battle HUD Style에 지정하면 재빌드 없이 외형을 조절한다.
UCLASS(BlueprintType)
class PROJECT_A_API UBattleHUDStyle : public UDataAsset
{
    GENERATED_BODY()
public:
    // 안내는 상점 등 기존 패널에 포함하지 않고 독립 레이어에 표시한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Notice", meta=(ClampMin="0.1", Units="s")) float NoticeDuration = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Notice", meta=(ClampMin="0", Units="s")) float NoticeFadeSeconds = .25f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Notice", meta=(ClampMin="100")) float NoticeWidth = 560.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Notice", meta=(ClampMin="0", ClampMax="1")) float NoticeScreenY = .65f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Notice", meta=(ClampMin="12", ClampMax="48")) float NoticeFontSize = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Icons", meta=(ClampMin="16",ClampMax="96",ToolTip="유닛 정보창 안의 액티브·패시브 아이콘 한 변 크기.")) float UnitInfoSkillIconSize = 48.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Icons", meta=(ClampMin="16",ClampMax="96",ToolTip="스킬 설명 카드 제목 옆 아이콘 한 변 크기. 아이템 설명 아이콘에는 적용하지 않는다.")) float SkillDescriptionIconSize = 48.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Icons", meta=(ClampMin="16",ClampMax="96",ToolTip="일반 호버 툴팁 제목 옆 아이콘 한 변 크기.")) float HoverTooltipIconSize = 48.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Tooltip Colors", meta=(ToolTip="<physical>...</> 물리 피해·공격력 계수.")) FLinearColor TooltipPhysicalColor = FLinearColor(1.f,.43f,.08f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Tooltip Colors", meta=(ToolTip="<magic>...</> 마법 피해·주문력 계수.")) FLinearColor TooltipMagicColor = FLinearColor(.12f,.65f,1.f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Tooltip Colors", meta=(ToolTip="<heal>...</> 회복량.")) FLinearColor TooltipHealColor = FLinearColor(.35f,.94f,.58f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Tooltip Colors", meta=(ToolTip="<shield>...</> 보호막량.")) FLinearColor TooltipShieldColor = FLinearColor(1.f,.7f,.2f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Tooltip Colors", meta=(ToolTip="<highlight>...</> 지속시간·기절·버프·디버프 수치.")) FLinearColor TooltipHighlightColor = FLinearColor(1.f,.92f,.3f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor", meta=(ToolTip="비워두면 기본 마우스 커서를 사용한다. 투명 배경 텍스처를 권장한다.")) TObjectPtr<UTexture2D> CursorIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor", meta=(ClampMin="8",ClampMax="256",ToolTip="커서 표시 크기. HUD 기준 해상도 배율과 별개인 Slate 단위.")) FVector2D CursorSize = FVector2D(48,48);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor", meta=(ClampMin="0",ClampMax="1",ToolTip="이미지 안의 실제 클릭 기준점. 왼쪽 위는 0,0 / 중앙은 0.5,0.5. 여백이 있으면 화살촉 위치에 맞춘다.")) FVector2D CursorHotspot = FVector2D::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleUnitInfoFontSizes UnitInfoFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleDescriptionFontSizes SkillDescriptionFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleDescriptionFontSizes ItemDescriptionFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleInventoryFontSizes InventoryFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleDamageFontSizes DamageFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleShopFontSizes ShopFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleTooltipFontSizes TooltipFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleAudioFontSizes AudioFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts") FBattleResultFontSizes ResultFonts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts", meta=(ToolTip="설명 카드 묶음이 화면을 넘을 때 본문을 자동으로 줄인다.")) bool bAutoShrinkDescriptionFonts = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fonts", meta=(ClampMin="8",ClampMax="32",ToolTip="자동 축소 하한. 원래 본문 크기가 이 값보다 작으면 원래 크기를 유지한다.")) float MinimumDescriptionFontSize = 11.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info") bool bHoverUnitInfo = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info", meta=(ClampMin="0",ClampMax="1")) float UnitHoverDelay = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info", meta=(ClampMin="340",ClampMax="500")) float HoverInfoWidth = 380.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info", meta=(ClampMin="260",ClampMax="500")) float UnitDetailWidth = 320.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info", meta=(ToolTip="스킬·장착 아이템 설명 카드 안쪽 여백. Left/Top/Right/Bottom으로 따로 조절한다.")) FMargin DescriptionPadding = FMargin(14.f,10.f,14.f,12.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info", meta=(ClampMin="0",ClampMax="64",ToolTip="스킬·장착 아이템 설명 카드 사이의 세로 간격.")) float DescriptionCardSpacing = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Icons", meta=(ToolTip="골드 보상 카드와 보유 골드, 구매/새로고침/판매 금액에 공통 사용. 비워두면 골드 문구를 표시한다.")) TObjectPtr<UTexture2D> GoldIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio", meta=(ToolTip="버튼/카드에 마우스가 들어갈 때 한 번 재생한다. 비워두면 무음.")) TObjectPtr<USoundBase> HoverSound = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio", meta=(ToolTip="활성화된 UI 항목을 왼쪽 클릭할 때 재생한다. 비워두면 무음.")) TObjectPtr<USoundBase> ClickSound = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Audio", meta=(ClampMin="0",ClampMax="1")) float UISoundVolume = .7f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D ReferenceSize = FVector2D(1920, 1080);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Icons") TObjectPtr<UTexture2D> StartCombatIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Icons") TObjectPtr<UTexture2D> ShopLockIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Icons") TObjectPtr<UTexture2D> ShopUnlockIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Start Combat") FVector2D StartCombatPosition = FVector2D(200, 24);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Start Combat") FVector2D StartCombatSize = FVector2D(240, 64);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InventoryPosition = FVector2D(24, 24);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InventorySize = FVector2D(160, 760);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") bool bInventoryFillHeight = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D MeterSize = FVector2D(350, 530);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D MeterMargin = FVector2D(24, 24);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout", meta=(ClampMin="0",ClampMax="64",ToolTip="라운드·배치 인원 패널과 피해량 패널 사이 간격.")) float RoundMeterGap = 12.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ToolTip="켜면 상점이 실제 화면 좌우를 채운다. 해제하면 Shop Size X를 사용한다.")) bool bShopFillScreenWidth = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ClampMin="0", ToolTip="화면 전체 너비 모드에서 상점 좌우 여백.")) float ShopSideMargin = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ToolTip="상점 크기. 전체 너비 모드에서는 Y(높이)만 사용한다.")) FVector2D ShopSize = FVector2D(1920, 240);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ClampMin="0", ToolTip="실제 화면 아래쪽과의 간격. 0이면 하단에 붙는다.")) float ShopBottomMargin = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ToolTip="상점 왼쪽 위를 기준으로 한 리롤 버튼 위치.")) FVector2D ShopRerollPosition = FVector2D(16, 58);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop") FVector2D ShopRerollSize = FVector2D(172, 64);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop") FVector2D ShopLockPosition = FVector2D(16, 134);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop") FVector2D ShopLockSize = FVector2D(172, 48);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ClampMin="0", ToolTip="유닛 카드가 시작되는 X 위치. 왼쪽 버튼 자리만큼 확보한다. 보상 카드는 전체 너비를 쓴다.")) float ShopCardsLeft = 204.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InfoSize = FVector2D(480, 600);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Unit Info", meta=(ClampMin="48",ClampMax="220",ToolTip="장착 아이템 한 칸 크기. 정보창 너비도 세 칸에 맞춰 자동 확보한다.")) float EquippedItemSize = 128.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor IncreasedStat = FLinearColor(.12f,.65f,1.f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") float TooltipWidth = 350.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FSlateFontInfo Font;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Background = FLinearColor(0.018f, 0.026f, 0.048f, 0.97f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Card = FLinearColor(0.08f, 0.105f, 0.16f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Outline = FLinearColor(0.38f, 0.44f, 0.56f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost") FLinearColor Cost1Border = FLinearColor(.45f,.49f,.55f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost") FLinearColor Cost2Border = FLinearColor(.12f,.65f,.30f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost") FLinearColor Cost3Border = FLinearColor(.10f,.40f,.95f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost") FLinearColor Cost4Border = FLinearColor(.62f,.22f,.90f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost") FLinearColor Cost5Border = FLinearColor(1.f,.65f,.12f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost", meta=(ClampMin="1",ClampMax="8",ToolTip="상점 유닛 카드의 테두리 두께. HUD 기준 해상도 단위.")) float ShopCostBorderWidth = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style|Shop Cost", meta=(ClampMin="0",ClampMax="1",ToolTip="호버할 때 코스트 테두리에 흰색을 섞어 밝게 만드는 정도.")) float ShopCostHoverHighlight = .3f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Accent = FLinearColor(1.f, 0.78f, 0.25f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Hover = FLinearColor(0.15f, 0.78f, 1.f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Physical = FLinearColor(1.f, 0.43f, 0.08f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Magical = FLinearColor(0.08f, 0.58f, 1.f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor TrueDamage = FLinearColor(1.f, 0.96f, 0.8f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") TObjectPtr<UTexture2D> DefaultUnitPortrait = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") TObjectPtr<UTexture2D> DefaultItemIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") TObjectPtr<UTexture2D> DefaultSkillIcon = nullptr;
};
