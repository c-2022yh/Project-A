#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../UI/BattleDamageMeter.h"
#include "../UI/BattleHUDWidget.h"
#include "../UI/BattleHUDStyle.h"
#include "../UI/BattleUIData.h"
#include "../Audio/BattleMusicActor.h"
#include "../Audio/BattleAudioSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../AutoBattlePlayerController.h"
#include "../AutoBattleGameMode.h"
#include "../Skills/SpellbladeSkills.h"
#include "../Skills/MeleeSplashPassiveSkill.h"
#include "../Skills/PriestHealingLightSkill.h"
#include "../Skills/ElementalistSkill.h"
#include "../Skills/HeroGrowthPassiveSkill.h"
#include "../Skills/HeroEvolutionComponent.h"
#include "../UI/HeroEvolutionChoiceWidget.h"
#include "Blueprint/WidgetTree.h"
#include "../UI/BasicButton.h"
#include "../UI/ProjectGameGuide.h"
#include "../UI/ProjectUITheme.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/RichTextBlock.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "../UI/SkillTooltipFormatter.h"
#include "../UI/BattleHUDDraw.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ShopManager.h"
#include "../Shop/RosterManager.h"
#include "../Shop/BenchManager.h"
#include "../Shop/ItemManager.h"
#include "../Shop/Tests/TestPlacement.h"
#include "../Shop/Tests/ShopTestGameMode.h"
#include "../Skills/UnitSkill.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "Input/HittestGrid.h"
#include "Widgets/SVirtualWindow.h"

namespace NativeBattleUITests
{
    struct FFixture
    {
        UWorld* World;
        UGameInstance* Instance;
        UDataTable* Table;
        FFixture()
        {
            World=UWorld::CreateWorld(EWorldType::Game,false);
            auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
            Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
            Table=NewObject<UDataTable>(World);Table->RowStruct=FUnitDefinition::StaticStruct();
        }
        ~FFixture(){World->BeginTearingDown();World->EndPlay(EEndPlayReason::EndPlayInEditor);GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}
        ABattleUnitBase* Unit(FName Id,EBattleTeam Team,int32 Q)
        {
            FUnitDefinition Data;Data.DisplayName=FText::FromName(Id);Data.BaseStats.MaxHealth=100;
            Data.BaseStats.Armor=100;Data.BaseStats.MagicResistance=100;Data.BaseStats.CriticalChance=0;
            Data.SkillClasses={UKnightShieldSkill::StaticClass()};Table->AddRow(Id,Data);
            auto* U=World->SpawnActor<ABattleUnitBase>();FDataTableRowHandle Row;Row.DataTable=Table;Row.RowName=Id;FString Error;
            if(!U->InitializeUnit(Row,Team,1,Error))return nullptr;
            auto* Tile=World->SpawnActor<ABoardTile>();Tile->HexQ=Q;Tile->TeamType=Team==EBattleTeam::Player?EBoardTileTeam::Player:EBoardTileTeam::Enemy;
            return U->PlaceOnTile(Tile)?U:nullptr;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeBattleDamageTest,"ProjectA.UI.DamageActualShieldOverkillAndLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNativeBattleDamageTest::RunTest(const FString& Parameters)
{
    NativeBattleUITests::FFixture F;
    auto* A=F.Unit(TEXT("Ally"),EBattleTeam::Player,0);auto* B=F.Unit(TEXT("Enemy"),EBattleTeam::Enemy,1);
    if(!TestNotNull(TEXT("Attacker"),A)||!TestNotNull(TEXT("Victim"),B))return false;
    A->StartCombat();B->StartCombat();auto* Meter=F.World->GetSubsystem<UBattleDamageMeter>();
    B->AddShield(TEXT("Shield"),30,5);
    FUnitDamageRequest Hit;Hit.Attacker=A;Hit.RawDamage=100;Hit.Type=EUnitDamageType::Physical;
    const auto Physical=B->ReceiveDamage(Hit);
    TestEqual(TEXT("Armor mitigation before accounting"),Physical.MitigatedDamage,50.f);
    TestEqual(TEXT("Shield damage included"),Physical.ShieldDamage,30.f);
    TestEqual(TEXT("Only remaining amount hits HP"),Physical.HealthDamage,20.f);
    B->ReceiveDamage(Hit);TestEqual(TEXT("Duplicate request does not double meter"),Meter->GetTotal(),50.f);
    Hit.DamageId=FGuid::NewGuid();Hit.Type=EUnitDamageType::Magical;Hit.RawDamage=20;B->ReceiveDamage(Hit);
    Hit.DamageId=FGuid::NewGuid();Hit.Type=EUnitDamageType::TrueDamage;Hit.RawDamage=10000;const auto Killing=B->ReceiveDamage(Hit);
    TestTrue(TEXT("Final hit kills"),Killing.bKilled);TestEqual(TEXT("Overkill excluded"),Killing.HealthDamage,70.f);
    auto Rows=Meter->GetEntries();if(!TestEqual(TEXT("One ally row"),Rows.Num(),1))return false;
    TestEqual(TEXT("Physical segment"),Rows[0].Physical,50.f);TestEqual(TEXT("Magic segment"),Rows[0].Magical,10.f);TestEqual(TEXT("True segment"),Rows[0].TrueDamage,70.f);
    A->StopCombat();B->StopCombat();TestEqual(TEXT("Result remains after combat stops"),Meter->GetTotal(),130.f);
    A->Destroy();TestEqual(TEXT("Destroyed source retains snapshot"),Meter->GetEntries()[0].Label.ToString(),FString(TEXT("Ally")));
    auto* C=F.Unit(TEXT("Next"),EBattleTeam::Player,2);C->StartCombat();
    TestEqual(TEXT("Next battle clears old damage"),Meter->GetTotal(),0.f);
    TestEqual(TEXT("Next battle contains new source only"),Meter->GetEntries().Num(),1);C->StopCombat();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeBattleHUDInteractionTest,"ProjectA.UI.NativePanelsTransactionsAndHover",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNativeBattleHUDInteractionTest::RunTest(const FString& Parameters)
{
    using namespace NativeBattleUITests;
    FFixture F;FURL URL;URL.AddOption(TEXT("game=/Script/Project_A.ShopTestGameMode"));F.World->SetGameMode(URL);F.World->InitializeActorsForPlay(URL);
    auto* Mode=CastChecked<AShopTestGameMode>(F.World->GetAuthGameMode());Mode->Match={EShopPhase::Preparation,1,3};
    auto* Manager=F.World->SpawnActor<AShopTransactionManager>();Manager->Shop=F.World->SpawnActor<AShopManager>();Manager->Roster=F.World->SpawnActor<ARosterManager>();Manager->Items=F.World->SpawnActor<AItemManager>();
    auto* Placement=NewObject<UTestPlacement>(Manager->Roster);Manager->Roster->Placement.SetObject(Placement);Manager->Roster->Placement.SetInterface(Placement);
    auto* Shop=Manager->Shop.Get();Shop->StartingGold=20;Shop->Catalog={{TEXT("Knight"),FText::FromString(TEXT("기사")),1}};
    Shop->RewardPool={{ERewardKind::Gold,NAME_None,1,1,1},{ERewardKind::Gold,NAME_None,1,1,2},{ERewardKind::Gold,NAME_None,1,1,3},{ERewardKind::Gold,NAME_None,1,1,4}};
    if(!TestTrue(TEXT("Prepare transaction backend"),Manager->EnterPreparation()))return false;
    auto* PC=F.World->SpawnActor<AAutoBattlePlayerController>();auto* Player=NewObject<ULocalPlayer>(GEngine);PC->SetPlayer(Player);
    auto* HUD=CreateWidget<UBattleHUDWidget>(PC);if(!TestNotNull(TEXT("Native widget without BP class"),HUD))return false;
    HUD->Style=NewObject<UBattleHUDStyle>(HUD);const auto Widget=HUD->TakeWidget();HUD->Layout();
    TestEqual(TEXT("Independent combat button region built"),HUD->Panels.Num(),8);
    for(const FVector2D Size:{FVector2D(1920,1080),FVector2D(1280,760),FVector2D(2560,1080)})
    {
        HUD->RootSize=Size;HUD->Layout();const auto& Rect=HUD->RegionRects[3];
        TestTrue(TEXT("Shop fills actual viewport from left edge"),FMath::IsNearlyZero(HUD->DesignOrigin.X+Rect.Left*HUD->DesignScale,.1));
        TestTrue(TEXT("Shop fills actual viewport to right edge"),FMath::IsNearlyEqual(HUD->DesignOrigin.X+Rect.Right*HUD->DesignScale,Size.X,.1));
        TestTrue(TEXT("Shop bottom has no letterbox gap"),FMath::IsNearlyEqual(HUD->DesignOrigin.Y+Rect.Bottom*HUD->DesignScale,Size.Y,.1));
        TestTrue(TEXT("Inventory ends above shop"),HUD->RegionRects[0].Bottom<Rect.Top);
        TestTrue(TEXT("Combat button is separate from inventory"),HUD->RegionRects[7].Left>=HUD->RegionRects[0].Right);
    }
    HUD->RootSize=FVector2D(1920,1080);HUD->Layout();
    FBattleHUDHit Buy;Buy.Action=EBattleHUDAction::Buy;Buy.Index=0;Buy.Revision=Shop->GetShopRevision();HUD->Execute(Buy);
    TestEqual(TEXT("UI card delegates purchase"),Manager->Roster->GetUnits().Num(),1);
    HUD->Execute(Buy);TestEqual(TEXT("Stale card cannot repeat purchase"),Manager->Roster->GetUnits().Num(),1);
    FBattleHUDHit Reroll;Reroll.Action=EBattleHUDAction::Reroll;HUD->Execute(Reroll);TestEqual(TEXT("UI reroll uses existing price"),Shop->GetGold(),17);
    FBattleHUDHit Lock;Lock.Action=EBattleHUDAction::Lock;HUD->Execute(Lock);TestTrue(TEXT("UI toggles existing lock"),Shop->IsShopLocked());
    int32 HoverSounds=0,ClickSounds=0;
    HUD->Style->HoverSound=NewObject<USoundWave>(HUD);HUD->Style->ClickSound=NewObject<USoundWave>(HUD);
    HUD->OnUISoundRequested.AddLambda([&](USoundBase* Sound){if(Sound==HUD->Style->HoverSound)++HoverSounds;if(Sound==HUD->Style->ClickSound)++ClickSounds;});
    ON_SCOPE_EXIT{HUD->OnUISoundRequested.Clear();};
    FBattleHUDHit Tip;Tip.Region=EBattleHUDRegion::Info;Tip.Action=EBattleHUDAction::Skill;Tip.Rect=FSlateRect(0,0,60,60);Tip.Key=TEXT("skill");Tip.Title=TEXT("스킬");Tip.Detail=TEXT("설명");
    HUD->RegionRects[2]=FSlateRect(400,100,740,620);HUD->RegionVisible[2]=true;HUD->AddHit(Tip);HUD->MouseDesign=FVector2D(420,120);HUD->bHasMouse=true;HUD->UpdateHover();
    TestEqual(TEXT("Hover keeps localized detail"),HUD->TooltipDetail,FString(TEXT("설명")));
    TestEqual(TEXT("Hover entry requests one sound"),HoverSounds,1);HUD->UpdateHover();HUD->UpdateHover();
    TestEqual(TEXT("Repeated hover updates stay silent"),HoverSounds,1);
    const FVector2D ClickAt=HUD->GetCachedGeometry().LocalToAbsolute(HUD->DesignOrigin+FVector2D(420,120)*HUD->DesignScale);
    const FPointerEvent SoundPress(0,ClickAt,ClickAt,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0,FModifierKeysState());
    HUD->PointerDown(EBattleHUDRegion::Info,SoundPress);
    TestEqual(TEXT("Left press requests click sound once"),ClickSounds,1);
    HUD->Style->UISoundVolume=0;HUD->PlayUISound(HUD->Style->ClickSound);
    TestEqual(TEXT("Muted UI requests no sound"),ClickSounds,1);HUD->Style->UISoundVolume=.7f;
    HUD->Layout();
    HUD->MouseDesign=FVector2D(HUD->RegionRects[4].Left+5,HUD->RegionRects[4].Top+5);HUD->UpdateHover();
    TestEqual(TEXT("Reading inside tooltip retains source"),HUD->TooltipDetail,FString(TEXT("설명")));
    FItemDefinition Item;Item.Bonuses.AttackDamage=20;Item.Description=FText::FromString(TEXT("실제 아이템 설명"));
    TestEqual(TEXT("Authored description replaces generated bonuses"),BattleUIData::ItemText(Item),FString(TEXT("일반 아이템\n실제 아이템 설명")));
    Item.Description=FText::GetEmpty();
    TestTrue(TEXT("Empty description falls back to real bonuses"),BattleUIData::ItemText(Item).Contains(TEXT("+20")));
    Item.Description=FText::FromString(TEXT("실제 아이템 설명"));
    auto* Unit=F.Unit(TEXT("Knight"),EBattleTeam::Player,0);PC->InspectedUnit=Unit;
    const FRosterUnit Owned=Manager->Roster->GetUnits()[0];
    FRosterUnitChange Move;Move.Edit=ERosterUnitEdit::Move;Move.Unit=Owned;Move.Destination={EUnitLocation::Board,0,0};
    TestTrue(TEXT("Deploy item-drop recipient"),Manager->Roster->GetBench()->ApplyChanges({Move},Mode->Match));
    Placement->BattleUnits.Add(Owned.Id,Unit);
    Manager->Items->ItemDefinitions=NewObject<UDataTable>(Manager->Items);Manager->Items->ItemDefinitions->RowStruct=FItemDefinition::StaticStruct();
    Item.Label=FText::FromString(TEXT("강철 검"));Manager->Items->ItemDefinitions->AddRow(TEXT("TestSword"),Item);Manager->Items->KillItemChance=1.f;
    const auto SupplyItem=[&](){Mode->Match.Phase=EShopPhase::Combat;Manager->GrantKillReward(FGuid::NewGuid());Mode->Match.Phase=EShopPhase::Preparation;};
    const auto StartDrag=[&](){HUD->bHasMouse=true;HUD->MouseDesign=FVector2D(40,500);const bool Began=HUD->BeginItemDrag(TEXT("TestSword"));HUD->MouseDesign.X+=100;HUD->UpdateItemDrag();return Began;};
    SupplyItem();TestTrue(TEXT("Item pointer starts pending drag"),StartDrag());
    TestFalse(TEXT("Empty-ground item drop is rejected"),HUD->ApplyItemDrop(nullptr));
    TestEqual(TEXT("Rejected drop preserves inventory"),Manager->Items->GetInventory().Num(),1);
    TestTrue(TEXT("Drag can retry same item"),StartDrag());TestTrue(TEXT("Drop equips via authoritative backend"),HUD->ApplyItemDrop(Unit));
    TestEqual(TEXT("Successful drag consumes one item"),Manager->Items->GetInventory().Num(),0);
    TArray<FName> Equipment;Manager->Roster->GetUnitEquipment(Owned.Id,Equipment);TestEqual(TEXT("Dropped item belongs to recipient"),Equipment.Num(),1);
    SupplyItem();TestTrue(TEXT("Begin drag before phase transition"),StartDrag());Mode->Match.Phase=EShopPhase::Combat;HUD->UpdateItemDrag();
    TestFalse(TEXT("Combat transition cancels item drag"),HUD->IsItemDragActive());TestEqual(TEXT("Canceled drag keeps inventory"),Manager->Items->GetInventory().Num(),1);Mode->Match.Phase=EShopPhase::Preparation;
    HUD->TooltipTitle.Reset();HUD->RootSize=FVector2D(1920,1080);HUD->Layout();
    // 선택/상점 등 실제 C++ 패널을 렌더러로 그린다. 게임 맵의 최종 배치 검증과는 구분한다.
    if(!GUsingNullRHI)
    {
        Widget->SetCanTick(false); // 실제 마우스가 없는 렌더 fixture의 수동 상태를 유지한다.
        auto* Renderer=new FWidgetRenderer(false);
        const FVector2D Size(1920,1080);
        auto* Target=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,false);
        auto Window=SNew(SVirtualWindow).Size(Size);Window->SetContent(Widget);FHittestGrid Grid;
        FBattleDamageEntry Example;Example.Label=FText::FromString(TEXT("기사"));Example.Physical=400;Example.Magical=100;Example.TrueDamage=50;HUD->DamageRows={Example};
        for(int32 I=1;I<6;++I){auto Row=Example;Row.EntryId=I;Row.Physical=400-I*40;HUD->DamageRows.Add(Row);}
        const auto Draw=[&](const TCHAR* Filename)
        {
            HUD->Layout();HUD->RegionVisible[1]=true;HUD->Panels[1]->SetVisibility(ESlateVisibility::Visible);
            Renderer->DrawWindow(Target,Grid,Window,1.f,Size,0.f);
            TArray<FColor> Pixels;FReadSurfaceDataFlags ReadFlags;ReadFlags.SetLinearToGamma(false);Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels,ReadFlags);
            TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(1920,1080,Pixels,PNG);
            const FString Path=FPaths::ProjectSavedDir()/TEXT("NativeBattleUI")/Filename;
            TestTrue(TEXT("Native HUD rendered to review image"),FFileHelper::SaveArrayToFile(PNG,*Path));
            if(Pixels.Num()==1920*1080)TestTrue(TEXT("Panel preserves dark tint in actual renderer"),Pixels[710*1920+32].R<150);
            const int32 TitleTop=FMath::RoundToInt(HUD->RegionRects[0].Top)+14;
            int32 WhitePixels=0;for(int32 Y=TitleTop;Y<TitleTop+32;++Y)for(int32 X=37;X<110;++X)if(Pixels.IsValidIndex(Y*1920+X)&&Pixels[Y*1920+X].R>190&&Pixels[Y*1920+X].G>190)++WhitePixels;
            TestTrue(TEXT("Localized title actually renders visible glyphs"),WhitePixels>20);
        };
        Draw(TEXT("NativePanels.png"));
        TestEqual(TEXT("Six damage entries visible without scrolling"),HUD->Hits.FilterByPredicate([](const auto& Hit){return Hit.Action==EBattleHUDAction::Damage;}).Num(),6);
        for(const auto& Hit:HUD->Hits)if(Hit.Action==EBattleHUDAction::Damage)
            TestFalse(TEXT("Damage details show no true-damage category"),Hit.Detail.Contains(TEXT("고정")));
        if(const auto* First=HUD->Hits.FindByPredicate([](const auto& Hit){return Hit.Key==TEXT("Damage.0");}))
            TestTrue(TEXT("Displayed damage sum excludes hidden true damage"),First->Detail.Contains(TEXT("총 피해량  500")));
        for(const auto& Hit:HUD->Hits)if(Hit.Action==EBattleHUDAction::Damage)
            TestTrue(TEXT("Visible damage row fits within meter"),Hit.Rect.Bottom<=HUD->RegionRects[1].Bottom-HUD->RegionRects[1].Top);
        HUD->SetAudioSettingsOpen(true);Draw(TEXT("NativeAudioSettings.png"));
        TestTrue(TEXT("Audio settings use the unified HUD"),HUD->RegionVisible[6]);
        HUD->SetAudioSettingsOpen(false);
        Draw(TEXT("NativePanels.png")); // 닫힌 팝업의 이전 프레임 히트 그리드를 갱신한다.
        const auto ShopPath=Grid.GetBubblePath(FVector2D(300,900),0,false);
        TestTrue(TEXT("Shop receives native Slate pointer events"),ShopPath.ContainsByPredicate([&](const FWidgetAndPointer& W){return W.Widget==HUD->Panels[3]->GetCachedWidget();}));
        const auto BoardPath=Grid.GetBubblePath(FVector2D(700,300),0,false);
        TestFalse(TEXT("Empty board is not covered by interactive HUD"),BoardPath.ContainsByPredicate([&](const FWidgetAndPointer& W){for(const auto& Panel:HUD->Panels)if(W.Widget==Panel->GetCachedWidget())return true;return false;}));
        const auto* ClickHit=HUD->Hits.FindByPredicate([](const auto& Hit){return Hit.Action==EBattleHUDAction::Buy;});
        if(TestNotNull(TEXT("Rendered shop creates clickable cards"),ClickHit))
        {
            const FVector2D At((ClickHit->Rect.Left+ClickHit->Rect.Right)*.5f,(ClickHit->Rect.Top+ClickHit->Rect.Bottom)*.5f);
            const TSet<FKey> Held={EKeys::LeftMouseButton},Released;
            const FPointerEvent Down(0,At,At,Held,EKeys::LeftMouseButton,0,FModifierKeysState());HUD->PointerDown(EBattleHUDRegion::Shop,Down);
            const int32 CountBefore=Manager->Roster->GetUnits().Num();Manager->RequestReroll();Draw(TEXT("NativeRefreshedShop.png"));
            const FPointerEvent Up(0,At,At,Released,EKeys::LeftMouseButton,0,FModifierKeysState());HUD->PointerUp(EBattleHUDRegion::Shop,Up);
            TestEqual(TEXT("Repaint between press and release cannot buy replacement offer"),Manager->Roster->GetUnits().Num(),CountBefore);
        }
        HUD->TooltipTitle=TEXT("방패 들기");HUD->TooltipDetail=BattleUIData::SkillText(Unit,Unit->GetEquippedSkills()[0]);HUD->MouseDesign=FVector2D(1100,450);Draw(TEXT("NativeSkillTooltip.png"));
        HUD->TooltipTitle=TEXT("색상 툴팁");
        HUD->TooltipDetail=TEXT("물리 피해 <physical>150 (공격력 180%)</>\n마법 피해 <magic>250 (주문력 200%)</>\n회복 <heal>120</> · 보호막 <shield>300</>\n기절 <highlight>1.5초</>");
        Draw(TEXT("NativeColoredTooltip.png"));
        HUD->TooltipTitle.Reset();PC->bIsUnitDragging=true;Draw(TEXT("NativeSaleBlocked.png"));PC->bIsUnitDragging=false;
        Mode->Match.Phase=EShopPhase::RewardSelection;Mode->Match.bRoundCleared=true;
        if(TestTrue(TEXT("Open real reward selection"),Manager->OpenRewards()))
        {
            Draw(TEXT("NativeRewards.png"));const int32 Before=Shop->GetGold();
            const int32 Amount=Shop->GetRewards()[0].GoldAmount;
            FBattleHUDHit Reward;Reward.Action=EBattleHUDAction::Reward;Reward.Index=0;Reward.Revision=Shop->GetRewardRevision();HUD->Execute(Reward);
            TestEqual(TEXT("Native reward card grants exactly the configured gold"),Shop->GetGold(),Before+Amount);
        }
        BeginCleanup(Renderer);
    }
    HUD->RemoveFromParent();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioPreferencesTest,"ProjectA.UI.AudioPreferencesClampAndSerialization",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAudioPreferencesTest::RunTest(const FString& Parameters)
{
    FBattleAudioVolumes Values;Values.Master=-1;Values.Music=2;Values.Effects=.35f;Values.UI=.7f;
    Values=UBattleAudioSubsystem::Normalize(Values);
    TestEqual(TEXT("Master cannot be negative"),Values.Master,0.f);TestEqual(TEXT("Music cannot exceed one"),Values.Music,1.f);
    auto* Saved=NewObject<UBattleAudioSaveGame>();Saved->Volumes=Values;
    TArray<uint8> Bytes;
    if(!TestTrue(TEXT("Audio preferences serialize without touching player save files"),UGameplayStatics::SaveGameToMemory(Saved,Bytes)))return false;
    const auto* Loaded=Cast<UBattleAudioSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if(!TestNotNull(TEXT("Audio preferences restored"),Loaded))return false;
    TestEqual(TEXT("Master mute persists"),Loaded->Volumes.Master,0.f);
    TestEqual(TEXT("Music volume persists"),Loaded->Volumes.Music,1.f);
    TestEqual(TEXT("Effects volume persists"),Loaded->Volumes.Effects,.35f);
    TestEqual(TEXT("UI volume persists"),Loaded->Volumes.UI,.7f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenHeadSelectionTest,"ProjectA.UI.ScreenHeadSelection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FScreenHeadSelectionTest::RunTest(const FString& Parameters)
{
    const FBox2D Body(FVector2D(100,100),FVector2D(160,220));
    const FVector2D Padding(20,28),Offset(0,-12);
    TestTrue(TEXT("Click just above large head selects unit"),AAutoBattlePlayerController::ScreenSelectionScore(FVector2D(130,70),Body,Padding,Offset)>=0);
    TestTrue(TEXT("Click beside body selects unit"),AAutoBattlePlayerController::ScreenSelectionScore(FVector2D(85,150),Body,Padding,Offset)>=0);
    TestTrue(TEXT("Distant empty board stays unselected"),AAutoBattlePlayerController::ScreenSelectionScore(FVector2D(50,50),Body,Padding,Offset)<0);
    TestTrue(TEXT("Closest overlapping body wins"),AAutoBattlePlayerController::ScreenSelectionScore(FVector2D(132,150),Body,Padding,Offset)
        <AAutoBattlePlayerController::ScreenSelectionScore(FVector2D(132,150),FBox2D(FVector2D(150,100),FVector2D(210,220)),Padding,Offset));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleMusicLifecycleTest,"ProjectA.UI.MusicLoopAndStop",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBattleMusicLifecycleTest::RunTest(const FString& Parameters)
{
    NativeBattleUITests::FFixture F;
    // 동적 오디오 델리게이트와 EndPlay는 초기화된 게임 월드에서 검증한다.
    FURL URL;URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    F.World->SetGameMode(URL);F.World->InitializeActorsForPlay(URL);
    auto* Music=F.World->SpawnActor<ABattleMusicActor>();
    if(!TestNotNull(TEXT("Music actor"),Music))return false;
    auto* Track = NewObject<USoundWave>(Music);
    Music->MusicAudio->SetSound(Track);Music->FadeInSeconds=0;Music->FadeOutSeconds=0;
    Music->DispatchBeginPlay();
    TestTrue(TEXT("Auto play starts requested music"),Music->IsMusicRequested());
    TestTrue(TEXT("Component-assigned track is not erased by an empty Music property"), Music->MusicAudio->Sound == Track && Music->Music == Track);
    TestTrue(TEXT("Background track is non-spatial"),!Music->MusicAudio->bAllowSpatialization&&!Music->MusicAudio->AttenuationOverrides.bAttenuate);
    Music->MusicAudio->OnAudioFinished.Broadcast();
    TestTrue(TEXT("Natural finish keeps loop requested"),Music->IsMusicRequested());
    Music->StopMusic();Music->MusicAudio->OnAudioFinished.Broadcast();
    TestFalse(TEXT("Explicit stop cannot restart on finish callback"),Music->IsMusicRequested());
    Music->bLoop=false;Music->PlayMusic();Music->MusicAudio->OnAudioFinished.Broadcast();
    TestFalse(TEXT("Non-looping track finishes"),Music->IsMusicRequested());
    Music->bLoop=true;Music->PlayMusic();Music->Destroy();
    TestFalse(TEXT("Map actor destruction stops music request"),Music->IsMusicRequested());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveUnitInfoStatsTest,"ProjectA.UI.LiveUnitInfoStats",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FLiveUnitInfoStatsTest::RunTest(const FString& Parameters)
{
    NativeBattleUITests::FFixture F;
    auto* Unit=F.Unit(TEXT("Info"),EBattleTeam::Player,0);
    if(!TestNotNull(TEXT("Unit"),Unit))return false;
    Unit->SetStarLevel(2);
    const FUnitStats Base=BattleUIData::BaseStatsForDisplay(Unit);
    TestEqual(TEXT("Two-star AD is baseline rather than an item increase"),Unit->FinalStats.AttackDamage,Base.AttackDamage);
    FUnitStatModifier Gear;Gear.Armor=30;
    TestTrue(TEXT("Equip armor"),Unit->ApplyUpgrade(TEXT("InfoGear"),Gear));
    TestEqual(TEXT("Info reads equipment in final armor"),Unit->FinalStats.Armor,Base.Armor+30);
    Unit->StartCombat();
    FUnitStatModifier Buff;Buff.AttackSpeedBonus=.5f;
    TestTrue(TEXT("Apply temporary ally buff"),Unit->AddModifier(TEXT("InfoBuff"),Buff,.1f));
    TestTrue(TEXT("Live speed increase visible against baseline"),Unit->FinalStats.AttackSpeed>Base.AttackSpeed);
    Unit->Tick(.2f);
    TestEqual(TEXT("Expired buff restores current displayed speed"),Unit->FinalStats.AttackSpeed,Base.AttackSpeed);
    TestEqual(TEXT("Equipment bonus remains after buff expiry"),Unit->FinalStats.Armor,Base.Armor+30);
    Unit->StopCombat();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitInfoHoverLayoutTest,"ProjectA.UI.UnitHoverInfoAndEffectStack",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUnitInfoHoverLayoutTest::RunTest(const FString& Parameters)
{
    using namespace NativeBattleUITests;FFixture F;
    FURL URL;URL.AddOption(TEXT("game=/Script/Project_A.AutoBattleGameMode"));F.World->SetGameMode(URL);F.World->InitializeActorsForPlay(URL);
    auto* Mode=F.World->GetAuthGameMode<AAutoBattleGameMode>();Mode->bEncounterReady=true;
    auto* PC=F.World->SpawnActor<AAutoBattlePlayerController>();PC->SetPlayer(NewObject<ULocalPlayer>(GEngine));
    FUnitDefinition Definition;Definition.DisplayName=FText::FromString(TEXT("룬 검사"));
    Definition.BaseStats.MaxHealth=900;Definition.BaseStats.AttackDamage=70;Definition.BaseStats.AbilityPower=100;
    Definition.BaseStats.Armor=35;Definition.BaseStats.MagicResistance=30;Definition.BaseStats.AttackSpeed=.9f;Definition.BaseStats.MaxMana=60;
    Definition.SkillClasses={USpellbladeCrossSlashSkill::StaticClass(),USpellbladeDualWieldSkill::StaticClass()};
    F.Table->AddRow(TEXT("Spellblade"),Definition);
    auto* Unit=F.World->SpawnActor<ABattleUnitBase>();FDataTableRowHandle Handle;Handle.DataTable=F.Table;Handle.RowName=TEXT("Spellblade");FString Error;
    if(!TestTrue(TEXT("Initialize Spellblade UI fixture"),Unit->InitializeUnit(Handle,EBattleTeam::Player,1,Error)))return false;
    auto* Tile=F.World->SpawnActor<ABoardTile>();Tile->TeamType=EBoardTileTeam::Player;Unit->PlaceOnTile(Tile);Mode->BattleUnits.Add(Unit);
    auto* Manager=F.World->SpawnActor<AShopTransactionManager>();Manager->Shop=F.World->SpawnActor<AShopManager>();Manager->Roster=F.World->SpawnActor<ARosterManager>();Manager->Items=F.World->SpawnActor<AItemManager>();
    auto* Placement=NewObject<UTestPlacement>(Manager->Roster);Manager->Roster->Placement.SetObject(Placement);Manager->Roster->Placement.SetInterface(Placement);
    auto* Items=NewObject<UDataTable>(F.World);Items->RowStruct=FItemDefinition::StaticStruct();Manager->Items->ItemDefinitions=Items;
    FItemDefinition Item;Item.Label=FText::FromString(TEXT("가죽 장화"));Item.Description=FText::FromString(TEXT("치명타 확률 +20%\n공격 시 추가 효과를 부여합니다."));Items->AddRow(TEXT("Boots"),Item);
    Unit->EquipmentQuery.BindLambda([](){return TArray<FName>{TEXT("Boots"),TEXT("Boots"),TEXT("Boots")};});
    auto* HUD=CreateWidget<UBattleHUDWidget>(PC);HUD->Style=NewObject<UBattleHUDStyle>(HUD);const auto Widget=HUD->TakeWidget();HUD->Layout();
    HUD->SetUnitHoverCandidate(Unit,.1f);TestFalse(TEXT("Hover delay suppresses brief pass"),IsValid(PC->InspectedUnit.Get()));
    HUD->SetUnitHoverCandidate(Unit,.11f);TestTrue(TEXT("Hover displays unit without click"),PC->InspectedUnit==Unit);
    HUD->Layout();
    TestEqual(TEXT("Both skills and all three item descriptions shown"),HUD->UnitDetailCards.Num(),5);
    TestEqual(TEXT("Dual wield has a real name"),BattleUIData::SkillName(Unit->GetEquippedSkills()[1]),FString(TEXT("쌍검술")));
    TestTrue(TEXT("Dual wield displays magical second hit"),BattleUIData::SkillText(Unit,Unit->GetEquippedSkills()[1]).Contains(TEXT("두 번째 마법 피해")));
    TestFalse(TEXT("Instant slash damage has no fabricated duration"),BattleUIData::SkillText(Unit,Unit->GetEquippedSkills()[0]).Contains(TEXT("지속시간")));
    TestTrue(TEXT("Compact main info width"),HUD->InfoMainRect.Right-HUD->InfoMainRect.Left<=400.f);
    for(const FVector2D Size:{FVector2D(1920,1080),FVector2D(1280,720),FVector2D(2560,1080)})
    {
        HUD->RootSize=Size;HUD->Layout();
        for(const auto& Card:HUD->UnitDetailCards)
        {
            TestTrue(TEXT("Description stays above shop"),Card.Rect.Bottom+HUD->RegionRects[2].Top<=HUD->RegionRects[3].Top);
            TestTrue(TEXT("Description stays inside screen"),Card.Rect.Top+HUD->RegionRects[2].Top>=0&&Card.Rect.Right+HUD->RegionRects[2].Left<=HUD->Style->ReferenceSize.X);
        }
    }
    HUD->RootSize=FVector2D(1920,1080);HUD->Layout();
    if(!GUsingNullRHI)
    {
        Widget->SetCanTick(false);auto* Renderer=new FWidgetRenderer(false);const FVector2D Size(1920,1080);
        auto* Target=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,false);auto Window=SNew(SVirtualWindow).Size(Size);Window->SetContent(Widget);FHittestGrid Grid;
        Renderer->DrawWindow(Target,Grid,Window,1.f,Size,0.f);
        TArray<FColor> Pixels;FReadSurfaceDataFlags Flags;Flags.SetLinearToGamma(false);Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels,Flags);
        TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(1920,1080,Pixels,PNG);
        TestTrue(TEXT("Saved stacked hover UI preview"),FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/TEXT("NativeBattleUI/HoverInfoThreeItems.png"))));
        BeginCleanup(Renderer);
    }
    HUD->Style->bAutoShrinkDescriptionFonts=false;
    HUD->Style->SkillDescriptionFonts.Title=28;HUD->Style->SkillDescriptionFonts.Body=12;
    HUD->Style->ItemDescriptionFonts.Title=14;HUD->Style->ItemDescriptionFonts.Body=9;
    HUD->Style->UnitInfoFonts.StatLabel=11;HUD->Style->UnitInfoFonts.StatValue=13;
    HUD->Layout();
    for(const auto& Card:HUD->UnitDetailCards)
    {
        TestEqual(TEXT("Independent editor title size applies"),Card.TitleFontSize,Card.bSkill?28.f:14.f);
        TestEqual(TEXT("Independent editor body size applies without forced minimum"),Card.BodyFontSize,Card.bSkill?12.f:9.f);
        TestTrue(TEXT("Configured text still fits its panel"),Card.Rect.Bottom+HUD->RegionRects[2].Top<HUD->RegionRects[3].Top);
    }
    HUD->Style->SkillDescriptionIconSize=64;HUD->Style->UnitInfoSkillIconSize=72;HUD->Layout();
    for(const auto& Card:HUD->UnitDetailCards)
    {
        TestEqual(TEXT("Skill description icon setting leaves item icons unchanged"),Card.IconSize,Card.bSkill?64.f:32.f);
        TestTrue(TEXT("Description divider stays below enlarged icon"),Card.HeaderHeight>=Card.Padding.Top+Card.IconSize);
    }
    // 여백 자체의 높이 증가는 생략 처리가 필요 없는 너비에서 검증한다.
    HUD->Style->UnitDetailWidth=500;HUD->Layout();
    TArray<float> Heights;
    for(const auto& Card:HUD->UnitDetailCards)Heights.Add(Card.Rect.Bottom-Card.Rect.Top);
    HUD->Style->DescriptionPadding.Bottom+=8.f;
    HUD->Style->DescriptionCardSpacing=18.f;
    HUD->Layout();
    for(int32 I=0;I<HUD->UnitDetailCards.Num();++I)
    {
        const auto& Card=HUD->UnitDetailCards[I];
        TestTrue(TEXT("Bottom padding expands description card"),FMath::IsNearlyEqual(Card.Rect.Bottom-Card.Rect.Top,Heights[I]+8.f));
        if(I>0)TestTrue(TEXT("Configured description spacing applies"),FMath::IsNearlyEqual(Card.Rect.Top-HUD->UnitDetailCards[I-1].Rect.Bottom,18.f));
    }
    HUD->Style->DescriptionPadding.Bottom-=8.f;HUD->Style->DescriptionCardSpacing=10.f;
    HUD->Style->bAutoShrinkDescriptionFonts=true;HUD->Style->MinimumDescriptionFontSize=8;
    HUD->Style->SkillDescriptionFonts.Body=24;HUD->Style->ItemDescriptionFonts.Body=20;
    HUD->Layout();
    for(const auto& Card:HUD->UnitDetailCards)
        TestTrue(TEXT("Automatic shrink respects configured lower bound"),Card.BodyFontSize>=8&&Card.BodyFontSize<=(Card.bSkill?24:20));
    HUD->SetUnitHoverCandidate(nullptr,0.f);TestFalse(TEXT("Leaving unit closes info immediately"),IsValid(PC->InspectedUnit.Get()));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillTooltipTemplateTest,"ProjectA.UI.SkillDescriptionFormats",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSkillTooltipTemplateTest::RunTest(const FString& Parameters)
{
    using namespace NativeBattleUITests;FFixture F;
    auto* Unit=F.Unit(TEXT("TooltipUnit"),EBattleTeam::Player,0);
    if(!TestNotNull(TEXT("Tooltip owner"),Unit))return false;
    Unit->FinalStats.AttackDamage=100;Unit->FinalStats.AbilityPower=200;Unit->StarLevel=2;
    auto* Splash=NewObject<UMeleeSplashPassiveSkill>(Unit);Splash->OwnerUnit=Unit;Splash->Settings=Splash->BuildSettings();
    const auto Format=[&](const UUnitSkillBase* Skill,const TCHAR* Text){return SkillTooltipFormatter::Format(Unit,Skill,Text);};
    TestEqual(TEXT("Damage and percent aliases use actual settings"),Format(Splash,TEXT("{DAMAGE:0} / {AD_RATIO}% / {SplashAttackDamageRatio:percent}")),FString(TEXT("50 / 50% / 50%")));
    TestEqual(TEXT("Decimals and common values"),Format(Splash,TEXT("{SplashAttackDamageRatio:3};{ad};{AP};{STAR}")),FString(TEXT("0.500;100;200;2")));
    TestEqual(TEXT("Unknown tokens and escaped braces remain readable"),Format(Splash,TEXT("{{AD}} {UNKNOWN} {AD:9}")),FString(TEXT("{AD} {UNKNOWN} {AD:9}")));
    Splash->Description=FText::FromString(TEXT("{NAME}: {DAMAGE:0} (공격력 {AD_RATIO}%)"));
    Splash->bAppendAutomaticTooltipStats=false;Splash->bShowTooltipHeader=false;
    TestEqual(TEXT("Authored description can fully replace automatic prose"),BattleUIData::SkillText(Unit,Splash),FString(TEXT("휩쓸기: 50 (공격력 50%)")));
    Splash->bShowTooltipHeader=true;
    TestTrue(TEXT("Header independently configurable"),BattleUIData::SkillText(Unit,Splash).StartsWith(TEXT("패시브\n")));
    Splash->bAppendAutomaticTooltipStats=true;
    TestTrue(TEXT("Legacy automatic values remain available"),BattleUIData::SkillText(Unit,Splash).Contains(TEXT("양옆 각각 물리 피해")));
    Splash->SplashAttackDamageRatio=.75f;
    TestEqual(TEXT("Editing coefficient updates tooltip without editing prose"),Format(Splash,TEXT("{DAMAGE} ({AD_RATIO}%)")),FString(TEXT("75 (75%)")));
    auto* Generic=NewObject<UArcherRapidFireSkill>(Unit);Generic->OwnerUnit=Unit;Generic->Settings.Effects.Reset();
    FUnitSkillEffect Damage;Damage.Kind=EUnitEffectKind::Damage;Damage.BaseValue=50;Damage.TwoStarBaseValue=70;
    Damage.AttackDamageRatio=1.5f;Damage.AbilityPowerRatio=.5f;Generic->Settings.Effects.Add(Damage);Generic->Settings.CastSeconds=.25f;
    FUnitSkillEffect Buff;Buff.Kind=EUnitEffectKind::Modifier;Buff.Duration=4;Buff.bOverrideModifierAtTwoStars=true;
    Buff.Modifier.ArmorReduction=.1f;Buff.TwoStarModifier.ArmorReduction=.5f;Buff.TwoStarModifier.DamageReduction=.4f;Generic->Settings.Effects.Add(Buff);
    TestEqual(TEXT("Generic effect uses actual two-star base and live AD AP"),Format(Generic,TEXT("{DAMAGE};{BASE};{AD_RATIO};{AP_RATIO};{EFFECT0.VALUE}")),FString(TEXT("320;70;150;50;320")));
    TestEqual(TEXT("Modifier duration and star override exclude damage placeholder duration"),Format(Generic,TEXT("{DURATION};{ARMOR_REDUCTION:0};{EFFECT1.DAMAGE_REDUCTION:0}")),FString(TEXT("4;50;40")));
    TestEqual(TEXT("Nested numeric settings fields"),Format(Generic,TEXT("{Settings.CastSeconds:2}")),FString(TEXT("0.25")));
    Generic->Settings.Effects[0].TwoStarBaseValue=-1;
    TestEqual(TEXT("Inherited star base scaling matches combat calculation"),Format(Generic,TEXT("{EFFECT0.BASE:0};{DAMAGE:0}")),FString(TEXT("90;340")));
    auto* Dual=NewObject<USpellbladeDualWieldSkill>(Unit);Dual->OwnerUnit=Unit;Dual->Settings=Dual->BuildSettings();
    TestEqual(TEXT("Split attacks expose both damage types and actual coefficients"),Format(Dual,TEXT("{PHYSICAL_DAMAGE};{MAGIC_DAMAGE};{DAMAGE};{AD_RATIO};{AP_RATIO}")),FString(TEXT("50;70;120;50;35")));
    auto* Heal=NewObject<UPriestHealingLightSkill>(Unit);Heal->OwnerUnit=Unit;Heal->Settings=Heal->BuildSettings();
    TestEqual(TEXT("At-100-AP fields correctly convert to damage coefficients"),Format(Heal,TEXT("{HEAL:0};{AP_RATIO};{OneStarHealingAt100AP:0}")),FString(TEXT("1080;540;300")));
    auto* Element=NewObject<UElementalistSkill>(Unit);Element->OwnerUnit=Unit;Element->Settings=Element->BuildSettings();
    TestEqual(TEXT("Both elemental forms can be described at once"),Format(Element,TEXT("{FROST_DAMAGE};{FIRE_DAMAGE};{FROST_AP_RATIO};{FIRE_AP_RATIO}")),FString(TEXT("600;900;300;450")));
    TestTrue(TEXT("Tooltip does not switch elemental form"),Element->GetForm()==EElementalForm::Frost);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillTooltipColorTest,"ProjectA.UI.SkillTooltipColors",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSkillTooltipColorTest::RunTest(const FString& Parameters)
{
    using namespace BattleHUDRichText;
    const auto Runs=Parse(TEXT("피해 <physical>150 <highlight>2초</> 180%</> 끝"));
    if(!TestEqual(TEXT("Nested colors split into visible runs"),Runs.Num(),5))return false;
    TestTrue(TEXT("Damage uses physical tone"),Runs[1].Tone==ETone::Physical);
    TestTrue(TEXT("Nested highlight uses its own tone"),Runs[2].Tone==ETone::Highlight);
    TestTrue(TEXT("Closing nested tone restores parent"),Runs[3].Tone==ETone::Physical);
    TestTrue(TEXT("Closing tag restores normal text"),Runs[4].Tone==ETone::Normal);
    const FString Unknown=TEXT("<unknown>123</> <magic>unclosed");
    FLine UnknownLine;UnknownLine.Runs=Parse(Unknown);
    TestEqual(TEXT("Unknown or unclosed markup remains readable"),UnknownLine.PlainText(),Unknown);
    auto* Style=NewObject<UBattleHUDStyle>();
    Style->TooltipPhysicalColor=FLinearColor(.1f,.2f,.3f,1.f);
    TestTrue(TEXT("Custom DA color applies to physical text"),Color(ETone::Physical,*Style).Equals(Style->TooltipPhysicalColor));
    TestTrue(TEXT("Untagged text stays white"),Color(ETone::Normal,*Style).Equals(FLinearColor::White));
    const auto Font=BattleHUDDraw::Font(*Style,15);
    const auto Plain=BattleHUDDraw::Wrap(TEXT("피해량 150과 마법 피해량 200\n지속시간 3초"),100,Font);
    const auto Rich=BattleHUDRichText::Wrap(TEXT("피해량 <physical>150</>과 마법 피해량 <magic>200</>\n지속시간 <highlight>3초</>"),100,Font);
    if(TestEqual(TEXT("Color tags do not consume wrapping width"),Rich.Num(),Plain.Num()))
        for(int32 I=0;I<Plain.Num();++I)TestEqual(TEXT("Visible line breaks match untagged text"),Rich[I].PlainText(),Plain[I]);
    for(const auto& Line:Rich)for(const auto& Run:Line.Runs)
        TestFalse(TEXT("Recognized tags are never rendered as glyphs"),Run.Text.Contains(TEXT("<")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroEvolutionChoiceLayoutTest, "ProjectA.UI.HeroEvolutionChoice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroEvolutionChoiceLayoutTest::RunTest(const FString& Parameters)
{
    NativeBattleUITests::FFixture F;
    FURL URL;URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));F.World->SetGameMode(URL);F.World->InitializeActorsForPlay(URL);
    auto* Hero=F.World->SpawnActor<ABattleUnitBase>();
    FUnitDefinition Source;Source.SkillClasses={UHeroFinalGrowthPassiveSkill::StaticClass()};F.Table->AddRow(TEXT("HeroChoice"),Source);
    const auto* Units=LoadObject<UDataTable>(nullptr,TEXT("/Game/Data/DT_Units.DT_Units"));
    if (!TestNotNull(TEXT("Existing unit table"),Units)) return false;
    for (const FName Name:{FName(TEXT("BlackKnight")),FName(TEXT("SpellBlade"))})
    {
        const auto* Row=Units->FindRow<FUnitDefinition>(Name,TEXT("Choice render"),false);
        if (!TestNotNull(TEXT("Final evolution row exists"),Row)) return false;
        F.Table->AddRow(Name,*Row);
    }
    FDataTableRowHandle Row;Row.DataTable=F.Table;Row.RowName=TEXT("HeroChoice");FString Error;
    if (!TestTrue(TEXT("Initialize selection source"),Hero->InitializeUnit(Row,EBattleTeam::Player,2,Error))) return false;
    Hero->bIsPartyHero=true;
    auto* Growth=CastChecked<UHeroFinalGrowthPassiveSkill>(Hero->GetEquippedSkills()[0]);
    Growth->NextUnitRow=TEXT("BlackKnight");Growth->AlternateUnitRow=TEXT("SpellBlade");Growth->RequiredParticipations=1;Growth->TotalParticipations=1;
    auto* PC=F.World->SpawnActor<AAutoBattlePlayerController>();PC->SetPlayer(NewObject<ULocalPlayer>(GEngine));
    auto* Choice=CreateWidget<UHeroEvolutionChoiceWidget>(PC);Choice->Configure(*Hero->HeroEvolution);
    const auto Widget=Choice->TakeWidget();TArray<UWidget*> Children;Choice->WidgetTree->GetAllWidgets(Children);
    const auto Buttons = Children.FilterByPredicate([](UWidget* W){return W->IsA<UBasicButton>();});
    TestEqual(TEXT("Two candidates and a separate confirmation"), Buttons.Num(), 3);
    int32 Requests = 0, RequestedIndex = INDEX_NONE;
    Choice->Choose = [&](int32 Index) { ++Requests; RequestedIndex = Index; return true; };
    UBasicButton* Candidate = nullptr;
    UBasicButton* Confirm = nullptr;
    for (auto* Child : Buttons)
    {
        auto* Button = CastChecked<UBasicButton>(Child);
        TestFalse(TEXT("Hover cannot change profession information"), bool(Button->HoverAction));
        const auto* Root = Cast<UPanelWidget>(Button->WidgetTree->RootWidget);
        if (Root && Root->GetChildrenCount() && Root->GetChildAt(0)->IsA<UTextBlock>()) Confirm = Button;
        else Candidate = Button;
    }
    if (!TestNotNull(TEXT("Click candidate"), Candidate) || !TestNotNull(TEXT("Confirmation"), Confirm)) return false;
    TestTrue(TEXT("Default choice can be confirmed immediately"), Confirm->GetIsEnabled());
    const auto* ConfirmLabel = CastChecked<UTextBlock>(CastChecked<UPanelWidget>(Confirm->WidgetTree->RootWidget)->GetChildAt(0));
    TestTrue(TEXT("Black knight is selected initially"), ConfirmLabel->GetText().ToString().Contains(TEXT("흑기사")));
    Candidate->Action();
    TestEqual(TEXT("Card click only selects"), Requests, 0);
    TestTrue(TEXT("Selection enables confirmation"), Confirm->GetIsEnabled());
    TestTrue(TEXT("Click switches to rune swordsman"), ConfirmLabel->GetText().ToString().Contains(TEXT("룬 검사")));
    Confirm->Action();
    TestEqual(TEXT("Confirmation commits once"), Requests, 1);
    TestEqual(TEXT("Selected final form is submitted"), RequestedIndex, 1);
    Confirm->Action();
    TestEqual(TEXT("Repeated confirmation is ignored"), Requests, 1);
    if (!GUsingNullRHI)
    {
        const FVector2D Size(1920,1080);auto* Renderer=new FWidgetRenderer(false);
        auto* Target=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,false);
        auto Window=SNew(SVirtualWindow).Size(Size);Window->SetContent(Widget);FHittestGrid Grid;
        Renderer->DrawWindow(Target,Grid,Window,1.f,Size,0.f);
        TArray<FColor> Pixels;FReadSurfaceDataFlags Flags;Flags.SetLinearToGamma(false);Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels,Flags);
        TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(1920,1080,Pixels,PNG);
        const FString Folder=FString(FPlatformProcess::UserTempDir());IFileManager::Get().MakeDirectory(*Folder,true);
        TestTrue(TEXT("Evolution selection rendered"),FFileHelper::SaveArrayToFile(PNG,*(Folder/TEXT("HeroEvolutionChoice.png"))));
        BeginCleanup(Renderer);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleGuideInteractionTest, "ProjectA.UI.TitleGuide",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitleGuideInteractionTest::RunTest(const FString& Parameters)
{
    NativeBattleUITests::FFixture F;
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    F.World->SetGameMode(URL);
    F.World->InitializeActorsForPlay(URL);
    auto* PC = F.World->SpawnActor<AAutoBattlePlayerController>();
    PC->SetPlayer(NewObject<ULocalPlayer>(GEngine));
    auto* Theme = NewObject<UProjectUITheme>(PC);
    Theme->Initialize();
    auto* Guide = CreateWidget<UProjectGameGuide>(PC);
    Guide->Configure(*Theme, FSimpleDelegate());
    const auto Widget = Guide->TakeWidget();
    TArray<UWidget*> Children;
    Guide->WidgetTree->GetAllWidgets(Children);
    TFunction<FString(UWidget*)> TextOf = [&TextOf](UWidget* Child) -> FString
    {
        if (const auto* Text = Cast<UTextBlock>(Child)) return Text->GetText().ToString();
        if (const auto* Text = Cast<URichTextBlock>(Child)) return Text->GetText().ToString();
        if (const auto* User = Cast<UUserWidget>(Child))
            return User->WidgetTree ? TextOf(User->WidgetTree->RootWidget) : FString();
        FString Result;
        if (const auto* Panel = Cast<UPanelWidget>(Child))
            for (auto* Content : Panel->GetAllChildren()) Result += TextOf(Content) + TEXT("\n");
        return Result;
    };
    const auto HasText = [&](const TCHAR* Text) { return TextOf(Guide).Contains(Text); };
    TestTrue(TEXT("Concept is visible"), HasText(TEXT("당신은 용사가 되어")));
    TestTrue(TEXT("Item retrieval is explained"), HasText(TEXT("장착한 아이템이 회수")));
    TestTrue(TEXT("Party list replaces codex"), HasText(TEXT("파티원 목록")));
    TestFalse(TEXT("Round guide removed"), HasText(TEXT("라운드 안내")));
    TestFalse(TEXT("Monster codex removed"), HasText(TEXT("몬스터 도감")));
    TestTrue(TEXT("Hero starts with actual two-star stats"), HasText(TEXT("2성 · 기본 능력치")));

    UBasicButton* PartyCard = nullptr;
    UBasicButton* OneStar = nullptr;
    UBasicButton* TwoStars = nullptr;
    UBasicButton* HeroCard = nullptr;
    for (auto* Child : Children)
    {
        auto* Button = Cast<UBasicButton>(Child);
        if (!Button) continue;
        const FString Text = TextOf(Button);
        if (Button->HoverAction && Text.Contains(TEXT("코스트"))) PartyCard = Button;
        if (Button->HoverAction && Text.Contains(TEXT("견습"))) HeroCard = Button;
        if (Text.TrimStartAndEnd() == TEXT("1성")) OneStar = Button;
        if (Text.TrimStartAndEnd() == TEXT("2성")) TwoStars = Button;
    }
    if (!TestNotNull(TEXT("Party card hover callback"), PartyCard)
        || !TestNotNull(TEXT("Hero card hover callback"), HeroCard)
        || !TestNotNull(TEXT("One-star control"), OneStar)
        || !TestNotNull(TEXT("Two-star control"), TwoStars)) return false;
    PartyCard->HoverAction();
    TestTrue(TEXT("Party defaults to one star"), HasText(TEXT("1성 · 기본 능력치")));
    TwoStars->Action();
    TestTrue(TEXT("Star control updates details"), HasText(TEXT("2성 · 기본 능력치")));
    HeroCard->HoverAction();
    TestEqual(TEXT("Hero hides star controls"), OneStar->GetVisibility(), ESlateVisibility::Collapsed);
    PartyCard->HoverAction();
    TestTrue(TEXT("Party star selection survives hero inspection"), HasText(TEXT("2성 · 기본 능력치")));
    OneStar->Action();
    TestTrue(TEXT("Can return to one star"), HasText(TEXT("1성 · 기본 능력치")));
    HeroCard->HoverAction();
    for (const auto* Unit : TActorRange<ABattleUnitBase>(F.World))
        TestTrue(TEXT("No live preview units left in title world"), Unit->IsActorBeingDestroyed());

    if (!GUsingNullRHI)
    {
        const FVector2D Size(1336, 827);
        auto* Renderer = new FWidgetRenderer(false);
        auto* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, false);
        auto Window = SNew(SVirtualWindow).Size(Size);
        Window->SetContent(Widget);
        FHittestGrid Grid;
        Renderer->DrawWindow(Target, Grid, Window, 1.f, Size, 0.f);
        // Auto-wrapped detail text needs another layout pass after its width is known.
        Renderer->DrawWindow(Target, Grid, Window, 1.f, Size, 0.f);
        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags;
        Flags.SetLinearToGamma(false);
        Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags);
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(1336, 827, Pixels, PNG);
        const FString Output = FPlatformProcess::UserTempDir() / FString(TEXT("ProjectA-TitleGuide.png"));
        TestTrue(TEXT("Guide rendered at supplied screenshot size"), FFileHelper::SaveArrayToFile(PNG, *Output));
        BeginCleanup(Renderer);
    }
    return true;
}
#endif
