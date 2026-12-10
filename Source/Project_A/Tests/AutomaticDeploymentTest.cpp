#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../AutoBattleGameMode.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"
#include "../BoardTile.h"
#include "../BenchTile.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ShopManager.h"
#include "../Shop/RosterManager.h"
#include "../Shop/ItemManager.h"
#include "../Shop/MainMapShopPlacement.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace AutomaticDeploymentTests
{
    struct FFixture
    {
        UWorld* World;AAutoBattleGameMode* Mode;ABoardManager* Board;
        TArray<ABattleUnitBase*> Players;
        FFixture(int32 PlayerCount,int32 Limit)
        {
            World=UWorld::CreateWorld(EWorldType::Game,false);
            auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
            auto* Instance=NewObject<UGameInstance>(GEngine);World->SetGameInstance(Instance);Context.OwningGameInstance=Instance;
            FURL URL;URL.AddOption(TEXT("game=/Script/Project_A.AutoBattleGameMode"));World->SetGameMode(URL);
            Board=World->SpawnActor<ABoardManager>();Board->TileClass=ABoardTile::StaticClass();Board->bAutoCalculateSpacing=false;
            World->InitializeActorsForPlay(URL);World->BeginPlay();
            Mode=World->GetAuthGameMode<AAutoBattleGameMode>();Mode->BoardManager=Board;Mode->MaxBoardUnits=Limit;
            Mode->BeginEncounterSetup();
            auto* Table=NewObject<UDataTable>(World);Table->RowStruct=FUnitDefinition::StaticStruct();
            FUnitDefinition Definition;Definition.BaseStats.MaxHealth=1000;Table->AddRow(TEXT("Unit"),Definition);
            const auto Spawn=[&](EBattleTeam Team)
            {
                auto* Unit=World->SpawnActor<ABattleUnitBase>();FDataTableRowHandle Row;Row.DataTable=Table;Row.RowName=TEXT("Unit");FString Error;
                check(Unit->InitializeUnit(Row,Team,1,Error));check(Mode->RegisterBattleUnit(Unit));return Unit;
            };
            for(int32 I=0;I<PlayerCount;++I)Players.Add(Spawn(EBattleTeam::Player));
            auto* Enemy=Spawn(EBattleTeam::Enemy);check(Enemy->PlaceOnTile(Board->GetTile(5,4)));
            check(Mode->CompleteEncounterSetup());Mode->StartPreparationPhase();
        }
        ~FFixture()
        {
            World->BeginTearingDown();World->EndPlay(EEndPlayReason::EndPlayInEditor);
            GEngine->DestroyWorldContext(World);World->DestroyWorld(false);
        }
        TArray<ABattleUnitBase*> BenchOrder() const
        {
            TArray<ABenchTile*> Slots;for(ABenchTile* Slot:Board->BenchSlots)Slots.Add(Slot);
            Slots.Sort([](const ABenchTile& A,const ABenchTile& B){return A.SlotIndex<B.SlotIndex;});
            TArray<ABattleUnitBase*> Result;
            for(auto* Slot:Slots)if(auto* Unit=Cast<ABattleUnitBase>(Slot->OccupiedUnit))Result.Add(Unit);
            return Result;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutomaticDeploymentTest,"ProjectA.Integration.AutomaticDeployment",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAutomaticDeploymentTest::RunTest(const FString& Parameters)
{
    using namespace AutomaticDeploymentTests;
    {
        FFixture F(5,4);
        if(!TestTrue(TEXT("First manually placed unit"),F.Board->TryPlaceUnitOnTile(F.Players[0],F.Board->GetTile(0,0))))return false;
        if(!TestTrue(TEXT("Second manually placed unit"),F.Board->TryPlaceUnitOnTile(F.Players[1],F.Board->GetTile(0,2))))return false;
        const auto Expected=F.BenchOrder();F.Board->BenchSlots.Swap(0,F.Board->BenchSlots.Num()-1);F.Board->Tiles.Swap(0,F.Board->Tiles.Num()-1);
        F.Mode->RequestCombatStart();
        TestEqual(TEXT("Start request fills only remaining capacity"),F.Mode->GetDeployedPlayerCount(),4);
        TestTrue(TEXT("Leftmost waiting unit uses first free bottom tile"),F.Board->GetTile(0,1)->OccupiedUnit==Expected[0]);
        TestTrue(TEXT("Next waiting unit skips occupied tile"),F.Board->GetTile(0,3)->OccupiedUnit==Expected[1]);
        TestTrue(TEXT("Existing units keep their formation"),F.Players[0]->CurrentTile==F.Board->GetTile(0,0)&&F.Players[1]->CurrentTile==F.Board->GetTile(0,2));
        TestTrue(TEXT("Excess waiting unit remains on bench"),Expected[2]->Placement==EUnitPlacement::Waiting);
        TestTrue(TEXT("Formation saved after filling"),F.Board->HasSavedPlayerFormation());
        F.Mode->RequestCombatStart();TestEqual(TEXT("Repeated start request cannot exceed limit"),F.Mode->GetDeployedPlayerCount(),4);
        FString Reason;for(auto* Unit:F.Players)TestTrue(TEXT("Reciprocal placement remains valid"),F.Board->ValidateUnitPlacementState(Unit,Reason));
    }
    {
        FFixture F(6,6);const auto Expected=F.BenchOrder();
        F.Mode->StartCombatPhase();
        TestTrue(TEXT("No manually deployed unit required"),F.Mode->CurrentPhase==EGamePhase::Combat);
        TestEqual(TEXT("Six units deployed"),F.Mode->GetDeployedPlayerCount(),6);
        for(int32 I=0;I<5;++I)TestTrue(TEXT("Bottom row filled left to right"),F.Board->GetTile(0,I)->OccupiedUnit==Expected[I]);
        TestTrue(TEXT("Sixth unit wraps to next row left edge"),F.Board->GetTile(1,0)->OccupiedUnit==Expected[5]);
        TestTrue(TEXT("Saved formation includes automatic placements"),F.Board->HasSavedPlayerFormation());
    }
    {
        FFixture F(1,4);F.Board->GetTile(0,0)->bBlocksMovement=true;
        F.Board->SetInteractionLocked(TEXT("AutoDeployTest"),true);
        F.Mode->RequestCombatStart();TestEqual(TEXT("Locked board prevents automatic movement"),F.Mode->GetDeployedPlayerCount(),0);
        F.Board->SetInteractionLocked(TEXT("AutoDeployTest"),false);F.Mode->StartCombatPhase();
        TestEqual(TEXT("Short bench deploys only available units"),F.Mode->GetDeployedPlayerCount(),1);
        TestTrue(TEXT("Blocked bottom tile is skipped"),F.Players[0]->CurrentTile==F.Board->GetTile(0,1));
        TestTrue(TEXT("Partial roster may still start combat"),F.Mode->CurrentPhase==EGamePhase::Combat);
    }
    {
        FFixture F(3,2);
        const auto Waiting = F.BenchOrder();
        Waiting.Last()->bIsPartyHero = true;
        F.Mode->RequestCombatStart();
        TestEqual(TEXT("Auto deployment still fills capacity"), F.Mode->GetDeployedPlayerCount(), 2);
        TestFalse(TEXT("Full board without hero rejects start"), F.Mode->ValidatePartyHeroDeployment());
        F.Mode->StartCombatPhase();
        TestTrue(TEXT("Direct start also keeps preparation without hero"), F.Mode->CurrentPhase == EGamePhase::Preparation);
        TestTrue(TEXT("Hero can replace a deployed unit at full capacity"), F.Board->TryPlaceUnitOnTile(Waiting.Last(), Waiting[0]->CurrentTile));
        TestTrue(TEXT("Hero on board satisfies start requirement"), F.Mode->ValidatePartyHeroDeployment());
        F.Mode->StartCombatPhase();
        TestTrue(TEXT("Combat starts after hero placement"), F.Mode->CurrentPhase == EGamePhase::Combat);
    }
    {
        FFixture F(1,2);
        F.Mode->StartingPartyHero = F.Players[0]->UnitData;
        F.Mode->MainMapUnitClass = ABattleUnitBase::StaticClass();
        if (!TestTrue(TEXT("Starting hero can be granted outside shop catalog"), F.Mode->EnsureStartingPartyHero())) return false;
        const auto Waiting = F.BenchOrder();
        const auto* Hero = Waiting.FindByPredicate([](const ABattleUnitBase* Unit) { return Unit->bIsPartyHero; });
        if (!TestNotNull(TEXT("Starting hero occupies a real bench slot"), Hero)) return false;
        TestEqual(TEXT("Starting hero is two stars"), (*Hero)->StarLevel, 2);
        TestTrue(TEXT("Starting hero is waiting, not deployed"), (*Hero)->Placement == EUnitPlacement::Waiting && !(*Hero)->bIsDeployed && !(*Hero)->CurrentTile);
        TestEqual(TEXT("Initial grant does not deploy units"), F.Mode->GetDeployedPlayerCount(), 0);
        const int32 Count = F.Mode->BattleUnits.Num();
        TestTrue(TEXT("Startup retry succeeds"), F.Mode->EnsureStartingPartyHero());
        TestEqual(TEXT("Startup retry does not duplicate hero"), F.Mode->BattleUnits.Num(), Count);
        auto* Transactions=F.World->SpawnActor<AShopTransactionManager>();
        Transactions->Shop=F.World->SpawnActor<AShopManager>();
        Transactions->Roster=F.World->SpawnActor<ARosterManager>();
        Transactions->Items=F.World->SpawnActor<AItemManager>();
        F.Mode->MainMapShop=Transactions; F.Mode->MainMapUnitDefinitions=const_cast<UDataTable*>(F.Players[0]->UnitData.DataTable.Get());
        auto* Placement=NewObject<UMainMapShopPlacement>(F.Mode);
        if (!TestTrue(TEXT("Import starting actors into real roster"), Placement->Initialize(*F.Mode,*Transactions->Roster,*Transactions->Items))) return false;
        auto* HeroActor=*Hero; const FGuid Id=Placement->FindUnitId(HeroActor);
        FUnitDefinition NewForm=HeroActor->Definition;NewForm.Cost=4;
        auto* Table=const_cast<UDataTable*>(HeroActor->UnitData.DataTable.Get());Table->AddRow(TEXT("NewForm"),NewForm);
        auto Target=HeroActor->UnitData;Target.RowName=TEXT("NewForm");FString Error;
        TestTrue(TEXT("Starting hero can change form"),HeroActor->TransformForEvolution(Target,Error));
        TestTrue(TEXT("Evolution refreshes roster metadata"),Placement->RefreshEvolvedUnit(HeroActor));
        FRosterUnit Entry;
        TestTrue(TEXT("Stable roster ID resolves after evolution"),Transactions->Roster->GetUnit(Id,Entry));
        TestEqual(TEXT("Roster uses new DT row"),Entry.UnitId,FName(TEXT("NewForm")));
        TestEqual(TEXT("Roster retains two-star state"),Entry.Stars,2);
        TestEqual(TEXT("Roster sees new base cost"),Entry.BaseCost,4);
        TestTrue(TEXT("Actor and roster ID are unchanged"),Placement->GetBattleUnit_Implementation(Id)==HeroActor);
    }
    return true;
}
#endif
