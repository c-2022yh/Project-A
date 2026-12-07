#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../AutoBattleGameMode.h"
#include "../UnifiedRoundManager.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"
#include "../BoardTile.h"
#include "../UI/UnitStatusWidget.h"
#include "../Skills/HeroGrowthPassiveSkill.h"
#include "../Skills/HeroEvolutionComponent.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ShopManager.h"
#include "../Shop/ItemManager.h"
#include "../Shop/Tests/TestPlacement.h"
#include "TimerManager.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardPreviewRoundTest,
    "ProjectA.Integration.RewardPreviewNextEnemiesAndLimit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRewardPreviewRoundTest::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    const uint64 SavedFrame=GFrameCounter;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(Instance);Context.OwningGameInstance=Instance;
    ON_SCOPE_EXIT
    {
        World->BeginTearingDown();World->EndPlay(EEndPlayReason::EndPlayInEditor);
        GEngine->DestroyWorldContext(World);World->DestroyWorld(false);
        GFrameCounter=SavedFrame;
    };
    FURL URL;URL.AddOption(TEXT("game=/Script/Project_A.AutoBattleGameMode"));
    World->SetGameMode(URL);
    auto* Mode=World->GetAuthGameMode<AAutoBattleGameMode>();
    auto* Board=World->SpawnActor<ABoardManager>();
    Board->TileClass=ABoardTile::StaticClass();Board->bAutoCalculateSpacing=false;
    World->InitializeActorsForPlay(URL);World->BeginPlay();
    World->GetTimerManager().Tick(.1f); ++GFrameCounter; // 초기 Encounter 예약을 먼저 완료한다.
    Mode->BoardManager=Board;Mode->bEncounterReady=true;Mode->MaxBoardUnits=2;
    auto* Flow=World->SpawnActor<AUnifiedRoundManager>();Mode->ManagedRoundManager=Flow;
    auto* Units=NewObject<UDataTable>(World);Units->RowStruct=FUnitDefinition::StaticStruct();
    FUnitDefinition UnitDefinition;UnitDefinition.BaseStats.MaxHealth=1000.f;
    Units->AddRow(TEXT("Unit"),UnitDefinition);
    Mode->MainMapUnitDefinitions=Units;Mode->MainMapUnitClass=ABattleUnitBase::StaticClass();
    auto* Rounds=NewObject<UDataTable>(World);Rounds->RowStruct=FAutoBattleRoundDefinition::StaticStruct();
    FAutoBattleRoundDefinition Next;Next.MaxDeployedUnits=4;
    FRoundEnemySpawn Enemy;Enemy.UnitRow=TEXT("Unit");Enemy.Row=5;Enemy.Column=1;Next.Enemies.Add(Enemy);
    Rounds->AddRow(TEXT("R2"),Next);Mode->RoundsTable=Rounds;
    auto Spawn=[&](EBattleTeam Team,int32 Row,int32 Column)
    {
        auto* Unit=World->SpawnActor<ABattleUnitBase>();FString Error;
        FDataTableRowHandle Handle;Handle.DataTable=Units;Handle.RowName=TEXT("Unit");
        TestTrue(TEXT("Initialize participant"),Unit->InitializeUnit(Handle,Team,1,Error));
        TestTrue(TEXT("Place participant"),Unit->PlaceOnTile(Board->GetTile(Row,Column)));
        Mode->BattleUnits.Add(Unit);return Unit;
    };
    auto* Ally=Spawn(EBattleTeam::Player,0,0);
    auto* PreviousEnemy=Spawn(EBattleTeam::Enemy,5,0);
    Mode->ManagedEncounterId=FGuid::NewGuid();
    if(!TestTrue(TEXT("Capture completed battle participants"),Mode->CaptureManagedUnits()))return false;
    Ally->StartCombat();
    FUnitDamageRequest Lethal;Lethal.RawDamage=10000.f;Ally->ReceiveDamage(Lethal);
    TestEqual(TEXT("Dead deployed ally still occupies deployment population"),Mode->GetDeployedPlayerCount(),1);
    TestEqual(TEXT("Alive team count still excludes dead ally"),Mode->GetAliveTeamCount(EBattleTeam::Player),0);
    Mode->ChangePhase(EGamePhase::RoundClear);
    if(!TestTrue(TEXT("Prepare preview"),Mode->PrepareManagedRewardPreview(1)))return false;
    TestEqual(TEXT("Reward source remains completed round"),Mode->CurrentRound,1);
    TestEqual(TEXT("Displayed round is next round"),Mode->GetDisplayedRound(),2);
    TestEqual(TEXT("Next deployment limit already applies"),Mode->MaxBoardUnits,4);
    TestEqual(TEXT("Allies are healed before rewards"),Ally->CurrentHP,Ally->FinalStats.MaxHealth);
    TestFalse(TEXT("Previous enemies removed"),Mode->BattleUnits.Contains(PreviousEnemy));
    auto* PreviewEnemy=Cast<ABattleUnitBase>(Board->GetTile(5,1)->OccupiedUnit);
    TestNotNull(TEXT("Next enemy shown on configured tile"),PreviewEnemy);
    TestTrue(TEXT("Repeated preview is safe"),Mode->PrepareManagedRewardPreview(1));
    TestTrue(TEXT("Repeated preview retains same enemy actor"),Board->GetTile(5,1)->OccupiedUnit==PreviewEnemy);
    TestFalse(TEXT("No preview after final round"),Mode->PrepareManagedRewardPreview(5));
    Ally->StatusWidgetClass=nullptr;Ally->RefreshStatusWidget();
    auto* Status=Cast<UUnitStatusWidget>(Ally->StatusWidget->GetUserWidgetObject());
    if(TestNotNull(TEXT("Unit status widget"),Status))
    {
        TestEqual(TEXT("Runtime item icons enlarged"),Status->ItemIconSize,36.f);
        Ally->StatusItemIconSize=48.f;Ally->RefreshStatusWidget();
        TestEqual(TEXT("Unit setting controls item size"),Status->ItemIconSize,48.f);
        TestTrue(TEXT("All three equipment icons fit"),Status->GetStatusDrawSize().X>=3.f*(48.f+3.f));
    }
    // 보상 준비가 끝나도 진화가 진행 중이면 상점/배치와 전투 진입을 차단한다.
    FUnitDefinition Growing = UnitDefinition; Growing.SkillClasses = {UHeroGrowthPassiveSkill::StaticClass()};
    Units->AddRow(TEXT("Growing"), Growing); Units->AddRow(TEXT("Evolved"), UnitDefinition);
    FDataTableRowHandle HeroRow; HeroRow.DataTable=Units; HeroRow.RowName=TEXT("Growing"); FString Error;
    if (!TestTrue(TEXT("Prepare evolving hero"), Ally->TransformForEvolution(HeroRow, Error))) return false;
    Ally->bIsPartyHero = true;
    auto* Growth = CastChecked<UHeroGrowthPassiveSkill>(Ally->GetEquippedSkills()[0]);
    Growth->RequiredParticipations=1; Growth->TotalParticipations=1; Growth->NextUnitRow=TEXT("Evolved");
    auto* Transactions=World->SpawnActor<AShopTransactionManager>();
    Transactions->Shop=World->SpawnActor<AShopManager>();
    Transactions->Roster=World->SpawnActor<ARosterManager>();
    Transactions->Items=World->SpawnActor<AItemManager>();
    auto* Placement=NewObject<UTestPlacement>(Transactions->Roster);
    Transactions->Roster->Placement.SetObject(Placement);Transactions->Roster->Placement.SetInterface(Placement);
    Mode->MainMapShop=Transactions;Mode->bManagedBridgeReady=true;
    FAutoBattleRoundDefinition Completed;
    for(int32 Amount=1;Amount<=4;++Amount){FRewardOffer Reward;Reward.Kind=ERewardKind::Gold;Reward.GoldAmount=Amount;Completed.RewardPool.Add(Reward);}
    Rounds->AddRow(TEXT("R1"),Completed);
    Flow->CurrentPhase=4;Flow->bAwaitingReward=true;Flow->RewardRequestId=FGuid::NewGuid();
    Mode->ManagedRewardRequested(1,Flow->RewardRequestId);
    TestEqual(TEXT("Reward cards exist before evolution completes"),Transactions->Shop->GetRewards().Num(),4);
    const int32 RewardRevision=Transactions->Shop->GetRewardRevision();
    TestTrue(TEXT("Evolution blocks interaction"), Mode->IsHeroEvolutionBlocking());
    TestTrue(TEXT("Transactions see settlement during evolution"), Mode->GetShopMatchState_Implementation().Phase==EShopPhase::Settlement);
    TestFalse(TEXT("Combat cannot start during evolution"), Mode->ValidatePartyHeroDeployment());
    TestTrue(TEXT("Reward selection is rejected during evolution"),Transactions->RequestReward(0,RewardRevision)==ETransactionResult::WrongPhase);
    ++GFrameCounter;
    World->GetTimerManager().Tick(.1f);
    TestEqual(TEXT("Deferred evolution applies the row"), Ally->UnitID, FName(TEXT("Evolved")));
    TestFalse(TEXT("Successful evolution releases its progression gate"), Mode->IsHeroEvolutionBlocking());
    TestTrue(TEXT("Reward selection resumes after evolution"),Mode->GetShopMatchState_Implementation().Phase==EShopPhase::RewardSelection);
    TestEqual(TEXT("Evolution never redraws the opened reward cards"),Transactions->Shop->GetRewardRevision(),RewardRevision);
    TestTrue(TEXT("Reward can be selected after evolution"),Transactions->RequestReward(0,RewardRevision)==ETransactionResult::Success);
    return true;
}
#endif
