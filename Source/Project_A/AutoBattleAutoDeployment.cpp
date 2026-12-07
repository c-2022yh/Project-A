#include "AutoBattleGameMode.h"
#include "UI/BattleHUDSubsystem.h"
#include "AutoBattlePlayerController.h"
#include "BattleUnitBase.h"
#include "BoardManager.h"
#include "BoardTile.h"
#include "BenchTile.h"
#include "Kismet/GameplayStatics.h"

bool AAutoBattleGameMode::ValidatePartyHeroDeployment()
{
    if (IsHeroEvolutionBlocking()) return false;
    // 주인공 표시가 없는 기존 전투 테스트는 그대로 허용한다.
    for (const auto* Unit : BattleUnits)
    {
        if (!IsValid(Unit) || Unit->TeamType != EBattleTeam::Player || !Unit->bIsPartyHero) continue;
        if (Unit->Placement == EUnitPlacement::Board && Unit->bIsDeployed && IsValid(Unit->CurrentTile)
            && Unit->CurrentTile->OccupiedUnit == Unit && Unit->IsAlive()) continue;
        StatusMessage = TEXT("용사를 전장에 배치해야 전투를 시작할 수 있습니다.");
        if (auto* UI = GetWorld()->GetSubsystem<UBattleHUDSubsystem>()) UI->ShowNotice(StatusMessage);
        return false;
    }
    return true;
}

bool AAutoBattleGameMode::AutoDeployWaitingUnits(FString& FailureReason)
{
    FailureReason.Reset();
    const auto* PC=Cast<AAutoBattlePlayerController>(UGameplayStatics::GetPlayerController(this,0));
    if(bAutoDeploymentInProgress||!bEncounterReady||CurrentPhase!=EGamePhase::Preparation||!bPreparationActive
        ||!IsValid(BoardManager)||!BoardManager->IsPlacementEnabled()||bManagedUnitDragging||bManagedItemDragging
        ||(PC&&PC->IsUnitDragActive()))
    {FailureReason=TEXT("준비 단계에서 드래그를 끝낸 뒤 전투를 시작하세요.");return false;}
    const int32 Before=GetDeployedPlayerCount();
    if(Before>MaxBoardUnits){FailureReason=TEXT("배치 인원이 출전 한도를 초과했습니다.");return false;}
    if(Before==MaxBoardUnits)return true;
    TGuardValue<bool> Guard(bAutoDeploymentInProgress,true);
    if(!BoardManager->TrySynchronizeBenchOccupancy(FailureReason))return false;

    TArray<ABenchTile*> Slots;
    for(ABenchTile* Slot:BoardManager->BenchSlots)if(IsValid(Slot))Slots.Add(Slot);
    Slots.Sort([](const ABenchTile& A,const ABenchTile& B){return A.SlotIndex<B.SlotIndex;});
    TArray<ABoardTile*> Targets;
    for(auto* Tile:BoardManager->GetPlayerTiles())
        if(IsValid(Tile)&&!Tile->bBlocksMovement&&!Tile->IsReserved()&&Tile->HasConsistentOccupancy()&&!Tile->OccupiedUnit)
            Targets.Add(Tile);
    // Row 0가 아군 최하단이며 Column 0부터 화면 왼쪽→오른쪽이다.
    Targets.Sort([](const ABoardTile& A,const ABoardTile& B){return A.Row==B.Row?A.Column<B.Column:A.Row<B.Row;});
    int32 NextTile=0;
    for(auto* Slot:Slots)
    {
        if(GetDeployedPlayerCount()>=MaxBoardUnits||!Targets.IsValidIndex(NextTile))break;
        auto* Unit=Cast<ABattleUnitBase>(Slot->OccupiedUnit);
        if(!IsValid(Unit)||!Unit->IsAlive()||Unit->TeamType!=EBattleTeam::Player||Unit->bInCombat
            ||Unit->Placement!=EUnitPlacement::Waiting||!BattleUnits.Contains(Unit))continue;
        if(!BoardManager->ValidateUnitPlacementState(Unit,FailureReason))return false;
        if(!BoardManager->TryPlaceUnitOnTile(Unit,Targets[NextTile++]))
        {FailureReason=BoardManager->LastPlacementFailureReason;return false;}
    }
    UE_LOG(LogTemp,Display,TEXT("AUTO_DEPLOY: round=%d before=%d after=%d limit=%d"),CurrentRound,Before,GetDeployedPlayerCount(),MaxBoardUnits);
    return true;
}
