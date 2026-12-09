#include "ProjectTitleScreen.h"
#include "BasicButton.h"
#include "ProjectGameGuide.h"
#include "ProjectUITheme.h"
#include "../Audio/BattleMusicActor.h"
#include "EngineUtils.h"
#include "../UnitTypes.h"
#include "Animation/SkeletalMeshActor.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"

#define LOCTEXT_NAMESPACE "ProjectTitleScreen"

namespace
{
const FName MainBattleMap(TEXT("/Game/Main/MainMap_Intergration"));
constexpr float MenuButtonHeight = 64.f;
constexpr float MenuButtonGap = 12.f;

void AddShowcaseUnit(UWorld& World, const UDataTable& Units, FName Id, FVector Location, float Yaw)
{
    const FUnitDefinition* Unit = Units.FindRow<FUnitDefinition>(Id, TEXT("Title showcase"), false);
    if (!Unit || !Unit->Visuals.SkeletalMesh) return;

    auto* Actor = World.SpawnActor<ASkeletalMeshActor>(Location, FRotator(0.f, Yaw, 0.f));
    if (!Actor) return;
    auto* Mesh = Actor->GetSkeletalMeshComponent();
    Mesh->SetSkeletalMeshAsset(Unit->Visuals.SkeletalMesh);
    FTransform Showcase = Unit->Visuals.VisualTransform;
    Showcase.MultiplyScale3D(FVector(0.34));
    Actor->SetActorTransform(Showcase * Actor->GetActorTransform());
    for (int32 Index = 0; Index < Unit->Visuals.MaterialOverrides.Num(); ++Index)
        if (Unit->Visuals.MaterialOverrides[Index]) Mesh->SetMaterial(Index, Unit->Visuals.MaterialOverrides[Index]);
    if (Unit->Animations.IdleAnimation) Mesh->PlayAnimation(Unit->Animations.IdleAnimation, true);
}
}

UProjectTitleScreen::UProjectTitleScreen(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    static ConstructorHelpers::FObjectFinder<UTexture2D> LogoAsset(
        TEXT("/Game/Art/UI/Title/Logo_HeroAppearance_v1.Logo_HeroAppearance_v1"));
    TitleLogo = LogoAsset.Object;
}

TSharedRef<SWidget> UProjectTitleScreen::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
        Canvas->SetClipping(EWidgetClipping::ClipToBounds);
        WidgetTree->RootWidget = Canvas;

        auto* Tint = WidgetTree->ConstructWidget<UBorder>();
        Tint->SetBrushColor(FLinearColor(0.008f, 0.016f, 0.036f, 0.24f));
        Tint->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* TintSlot = Canvas->AddChildToCanvas(Tint);
        TintSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        TintSlot->SetOffsets(FMargin(0.f));

        Theme = NewObject<UProjectUITheme>(this);
        Theme->Initialize();
        MenuColumn = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TitleLogo"));
        Logo->SetBrushFromTexture(TitleLogo, true);
        auto* LogoScale = WidgetTree->ConstructWidget<UScaleBox>();
        LogoScale->SetStretch(EStretch::ScaleToFit);
        LogoScale->SetContent(Logo);
        auto* LogoFrame = WidgetTree->ConstructWidget<USizeBox>();
        LogoFrame->SetWidthOverride(450.f);
        LogoFrame->SetHeightOverride(150.f);
        LogoFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
        LogoFrame->SetContent(LogoScale);
        UProjectUITheme::Pin(*Canvas, *LogoFrame, FVector2D(0.085, 0.56),
            FVector2D(0.5, 1.f), FVector2D(130.f, -28.f));

        const auto AddMenuButton = [this](const FText& Label, TFunction<void()> Action, float TopPadding)
        {
            auto* Button = CreateWidget<UBasicButton>(this);
            Button->SetTheme(*Theme);
            Button->SetLabel(Label);
            Button->Action = MoveTemp(Action);
            auto* Size = WidgetTree->ConstructWidget<USizeBox>();
            Size->SetWidthOverride(260.f);
            Size->SetHeightOverride(MenuButtonHeight);
            Size->SetContent(Button);
            auto* ButtonSlot = MenuColumn->AddChildToVerticalBox(Size);
            ButtonSlot->SetHorizontalAlignment(HAlign_Left);
            ButtonSlot->SetPadding(FMargin(0.f, TopPadding, 0.f, 0.f));
        };
        AddMenuButton(LOCTEXT("Start", "게임 시작"), [this] { StartGame(); }, 0.f);
        AddMenuButton(LOCTEXT("Guide", "가이드"), [this] { OpenGuide(); }, MenuButtonGap);
        AddMenuButton(LOCTEXT("Quit", "종료"), [this]
        {
            UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
        }, MenuButtonGap);
        UProjectUITheme::Pin(*Canvas, *MenuColumn, FVector2D(0.085, 0.56), FVector2D::ZeroVector, FVector2D::ZeroVector);
    }
    return Super::RebuildWidget();
}

void UProjectTitleScreen::StartGame()
{
    UGameplayStatics::OpenLevel(this, MainBattleMap);
}

void UProjectTitleScreen::OpenGuide()
{
    if (!Guide)
    {
        Guide = CreateWidget<UProjectGameGuide>(this);
        if (!Guide) return;
        Guide->Configure(*Theme, FSimpleDelegate::CreateUObject(this, &UProjectTitleScreen::CloseGuide));
        auto* Canvas = CastChecked<UCanvasPanel>(WidgetTree->RootWidget);
        auto* GuideSlot = Canvas->AddChildToCanvas(Guide);
        GuideSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        GuideSlot->SetOffsets(FMargin(0.f));
        GuideSlot->SetZOrder(1);
    }
    MenuColumn->SetIsEnabled(false);
    Guide->SetVisibility(ESlateVisibility::Visible);
    Guide->SetUserFocus(GetOwningPlayer());
}

void UProjectTitleScreen::CloseGuide()
{
    Guide->SetVisibility(ESlateVisibility::Collapsed);
    MenuColumn->SetIsEnabled(true);
    SetUserFocus(GetOwningPlayer());
}

AProjectTitleGameMode::AProjectTitleGameMode()
{
    DefaultPawnClass = nullptr;
}

void AProjectTitleGameMode::BeginPlay()
{
    Super::BeginPlay();
    // 타이틀에도 기존 음악 BP를 사용한다. 맵에 배치된 음악이 있으면 중복 생성하지 않는다.
    bool bHasMusic = false;
    for (TActorIterator<ABattleMusicActor> It(GetWorld()); It; ++It) { bHasMusic = true; break; }
    if (!bHasMusic)
        if (UClass* MusicClass = LoadClass<ABattleMusicActor>(nullptr, TEXT("/Game/BluePrints/Audio/BP_BattleMusic.BP_BattleMusic_C")))
            GetWorld()->SpawnActor<ABattleMusicActor>(MusicClass);
    const auto* Units = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Units.DT_Units"));
    if (!Units) return;
    AddShowcaseUnit(*GetWorld(), *Units, TEXT("Knight"), FVector(0, 165, 0), 97.f);
    AddShowcaseUnit(*GetWorld(), *Units, TEXT("Archer"), FVector(115, 251, 0), 118.f);
    AddShowcaseUnit(*GetWorld(), *Units, TEXT("Mage"), FVector(90, 72, 0), 86.f);
}

void AProjectTitleGameMode::PostLogin(APlayerController* Player)
{
    Super::PostLogin(Player);
    if (!Player || !Player->IsLocalController() || !FApp::CanEverRender()) return;

    auto* Camera = GetWorld()->SpawnActor<ACameraActor>(FVector(-510, 0, 135), FRotator(-6, 0, 0));
    if (Camera)
    {
        Camera->GetCameraComponent()->SetFieldOfView(57.f);
        Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
        Player->SetViewTarget(Camera);
    }

    auto* Title = CreateWidget<UProjectTitleScreen>(Player);
    if (!Title) return;
    Title->SetIsFocusable(true);
    Title->AddToPlayerScreen();
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Title->TakeWidget());
    Player->SetInputMode(Mode);
    Player->bShowMouseCursor = true;
}

#undef LOCTEXT_NAMESPACE
