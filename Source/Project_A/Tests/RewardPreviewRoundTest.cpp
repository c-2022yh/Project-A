#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../AutoBattleGameMode.h"
#include "../UnifiedRoundManager.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"
#include "../BoardTile.h"
#include "../UI/UnitStatusWidget.h"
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
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(Instance);Context.OwningGameInstance=Instance;
    ON_SCOPE_EXIT
    {
        World->BeginTearingDown();World->EndPlay(EEndPlayReason::EndPlayInEditor);
        GEngine->DestroyWorldContext(World);World->DestroyWorld(false);
    };
    FURL URL;URL.AddOption(TEXT("game=/Script/Project_A.AutoBattleGameMode"));
    World->SetGameMode(URL);
    auto* Mode=World->GetAuthGameMode<AAutoBattleGameMode>();
    auto* Board=World->SpawnActor<ABoardManager>();
    Board->TileClass=ABoardTile::StaticClass();Board->bAutoCalculateSpacing=false;
    World->InitializeActorsForPlay(URL);World->BeginPlay();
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
    Ally->CurrentHP=10.f;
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
    return true;
}
#endif
