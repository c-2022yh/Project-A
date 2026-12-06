#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../AutoBattleGameMode.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"
#include "../BoardTile.h"
#include "../BenchTile.h"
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
    return true;
}
#endif
