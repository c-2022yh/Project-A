#include "AutoBattleGameMode.h"
#include "Blueprint/UserWidget.h"
#include "BoardManager.h"
#include "BattleUnitBase.h"
#include "BenchTile.h"
#include "EngineUtils.h"
#include "Shop/ItemManager.h"
#include "Shop/MainMapShopPlacement.h"
#include "Shop/RosterManager.h"
#include "Shop/ShopManager.h"
#include "Shop/ShopTransactionManager.h"
#include "UObject/UnrealType.h"
#include "Widgets/SWidget.h"

namespace
{
    template<typename ActorType>
    ActorType* FindOrSpawnShopActor(UWorld& World, const TCHAR* DefaultClass = nullptr)
    {
        ActorType* Found = nullptr;
        for (TActorIterator<ActorType> It(&World); It; ++It)
        {
            if (Found) return nullptr;
            Found = *It;
        }
        if (Found) return Found;
        UClass* Class = DefaultClass ? LoadClass<ActorType>(nullptr, DefaultClass) : ActorType::StaticClass();
        return Class ? World.SpawnActor<ActorType>(Class) : nullptr;
    }
}

bool AAutoBattleGameMode::EnsureStartingPartyHero()
{
    if (StartingPartyHero.IsNull()) return true;
    if (!IsValid(BoardManager) || !StartingPartyHero.GetRow<FUnitDefinition>(TEXT("Starting party hero"))) return false;
    // 초기화 재시도 중에는 이미 지급한 액터를 재사용한다.
    for (const auto* Unit : BattleUnits)
        if (IsValid(Unit) && Unit->TeamType == EBattleTeam::Player && Unit->bIsPartyHero) return true;

    ABenchTile* FreeSlot = BoardManager->GetFreeBenchSlot();
    UClass* SpawnClass = MainMapUnitClass.LoadSynchronous();
    if (!FreeSlot || !SpawnClass || SpawnClass->HasAnyClassFlags(CLASS_Abstract)) return false;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero = GetWorld()->SpawnActor<ABattleUnitBase>(SpawnClass, FreeSlot->GetSurfaceLocation(), FRotator::ZeroRotator, Params);
    if (!IsValid(Hero)) return false;
    FString Error;
    Hero->bIsPartyHero = true;
    const FVector WaitingLocation = FreeSlot->GetSurfaceLocation() + FVector(0.f, 0.f, 1.f);
    if (!Hero->InitializeUnit(StartingPartyHero, EBattleTeam::Player, 2, Error)
        || !Hero->SetWaitingPlacement(WaitingLocation))
    {
        Hero->Destroy();
        UE_LOG(LogTemp, Error, TEXT("Starting party hero initialization failed: %s"), *Error);
        return false;
    }
    BattleUnits.Add(Hero);
    if (!BoardManager->TrySynchronizeBenchOccupancy(Error))
    {
        BattleUnits.Remove(Hero);
        Hero->Destroy();
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("STARTING_PARTY_HERO: row=%s stars=2 bench=%d"), *StartingPartyHero.RowName.ToString(), FreeSlot->SlotIndex);
    return true;
}

bool AAutoBattleGameMode::InitializeMainMapShop()
{
    if (IsValid(MainMapShop) && MainMapShop->IsConfigured()) return true;
    FString FailureReason;
    if (!IsValid(BoardManager) || !BoardManager->TrySynchronizeBenchOccupancy(FailureReason))
    {
        UE_LOG(LogTemp, Error, TEXT("MainMap shop bench initialization failed: %s"), *FailureReason);
        return false;
    }
    UWorld& World = *GetWorld();
    if (!EnsureStartingPartyHero()) return false;
    AShopTransactionManager* Transactions = FindOrSpawnShopActor<AShopTransactionManager>(World);
    if (!IsValid(Transactions)) return false;
    if (!Transactions->Shop)
        Transactions->Shop = FindOrSpawnShopActor<AShopManager>(World, TEXT("/Game/BluePrints/Shop/BP_ShopManager.BP_ShopManager_C"));
    if (!Transactions->Roster)
        Transactions->Roster = FindOrSpawnShopActor<ARosterManager>(World, TEXT("/Game/BluePrints/Shop/BP_RosterManager.BP_RosterManager_C"));
    if (!Transactions->Items)
        Transactions->Items = FindOrSpawnShopActor<AItemManager>(World, TEXT("/Game/BluePrints/Shop/BP_ItemManager.BP_ItemManager_C"));
    if (!IsValid(Transactions->Shop) || !IsValid(Transactions->Roster) || !IsValid(Transactions->Items)) return false;

    UMainMapShopPlacement* Placement = NewObject<UMainMapShopPlacement>(this);
    if (!Placement->Initialize(*this, *Transactions->Roster, *Transactions->Items)) return false;
    const UDataTable* Table = Placement->GetUnitDefinitions();
    AShopManager& Shop = *Transactions->Shop;
    Shop.ConfigureCatalogFromUnits(Table);
    if (Shop.StartingGold == 0) Shop.StartingGold = MainMapShopStartingGold;
    if (Shop.Catalog.IsEmpty()) return false;
    if (RoundsTable.IsNull() && Shop.RewardPool.IsEmpty())
    {
        for (const FShopOffer& Offer : Shop.Catalog)
            if (Offer.Cost == 1) Shop.RewardPool.Add({ERewardKind::Unit, Offer.UnitId, 1, 1.f});
        // 1코스트 기물 수가 적은 편성에서도 보상 카드 수를 채울 수 있게 한다.
        for (const FShopOffer& Offer : Shop.Catalog)
            if (Shop.RewardPool.Num() < AShopManager::RewardSlots && Offer.Cost != 1)
                Shop.RewardPool.Add({ERewardKind::Unit, Offer.UnitId, 1, 1.f});
    }
    if (RoundsTable.IsNull() && Shop.RewardPool.Num() < AShopManager::RewardSlots) return false;
    if (!RoundsTable.IsNull())
    {
        Shop.UnifiedRoundOdds.Reset();
        const FRandomItemRewardPools RandomItemPools = Transactions->Items->GetRandomRewardPools();
        for (int32 Round = 1; Round <= 5; ++Round)
        {
            const auto* Definition = GetUnifiedRound(Round);
            TSet<FString> Unique;
            if (!Definition) return false;
            if (!Definition->ShopCostWeights.IsEmpty())
            {
                bool bValidOdds = Definition->ShopCostWeights.Num() == 5;
                bool bHasEligibleCost = false;
                for (int32 Index = 0; Index < Definition->ShopCostWeights.Num(); ++Index)
                {
                    const float Weight = Definition->ShopCostWeights[Index];
                    bValidOdds &= FMath::IsFinite(Weight) && Weight >= 0.f;
                    if (FMath::IsFinite(Weight) && Weight > 0.f)
                        bHasEligibleCost |= Shop.Catalog.ContainsByPredicate([Index](const FShopOffer& Offer)
                        { return Offer.Cost == Index + 1; });
                }
                if (!bValidOdds || !bHasEligibleCost)
                {
                    ManagedError(FString::Printf(TEXT("Unified round R%d ShopCostWeights needs five non-negative finite weights and an available unit cost with positive weight."), Round));
                    return false;
                }
                FShopRoundOdds Odds;
                Odds.CostWeights = Definition->ShopCostWeights;
                Shop.UnifiedRoundOdds.Add(Round, MoveTemp(Odds));
            }
            // 마지막 라운드는 보상 선택 없이 종료하므로 보상 풀은 검사하지 않는다.
            if (Round == 5) continue;
            for (const FRewardOffer& Reward : Definition->RewardPool)
            {
                if (Reward.Weight == 0.f) continue;
                const bool Valid = Shop.IsRewardValid(Reward, [Transactions](FName Id)
                {
                    FItemDefinition Item;
                    return Transactions->Items->GetItem(Id, Item);
                }, RandomItemPools);
                FString Key = FString::Printf(TEXT("%d:%s:%d"), static_cast<int32>(Reward.Kind),
                    Reward.Kind == ERewardKind::RandomUnit ? *FString::Printf(TEXT("Cost%d"), Reward.UnitCost)
                        : Reward.Kind == ERewardKind::RandomItem ? TEXT("RandomItem")
                        : Reward.Kind == ERewardKind::RandomItemPair ? TEXT("RandomItemPair")
                        : Reward.Kind == ERewardKind::Gold ? TEXT("Gold") : *Reward.DefinitionId.ToString(),
                    (Reward.Kind == ERewardKind::Unit || Reward.Kind == ERewardKind::RandomUnit) ? Reward.Stars
                        : Reward.Kind == ERewardKind::Gold ? Reward.GoldAmount : 0);
                if(Reward.Kind==ERewardKind::RandomItem||Reward.Kind==ERewardKind::RandomItemPair)Key+=FString::Printf(TEXT(":Rarity%d"),static_cast<int32>(Reward.ItemRarity));
                const TCHAR* Failure = !FMath::IsFinite(Reward.Weight) || Reward.Weight < 0.f
                    ? TEXT("Weight must be finite and positive (zero disables the candidate)")
                    : Unique.Contains(Key) ? TEXT("Duplicate reward candidate; combine its Weight into one entry")
                    : !Valid ? TEXT("No eligible unit/item in the selected pool, or invalid reward settings") : nullptr;
                if (Failure)
                {
                    ManagedError(FString::Printf(TEXT("Invalid reward in unified round R%d: %s; %s"), Round, *Key, Failure));
                    return false;
                }
                Unique.Add(Key);
            }
            if (Unique.Num() < AShopManager::RewardSlots)
            {
                ManagedError(FString::Printf(TEXT("Unified round R%d needs at least four distinct reward candidates."), Round));
                return false;
            }
        }
    }

    MainMapShop = Transactions;
    MainMapShopPlacement = Placement;
    Transactions->OnRewardReceived.AddUniqueDynamic(this, &AAutoBattleGameMode::ManagedRewardReceived);
    BoardManager->OnUnitMovedToBench.AddUniqueDynamic(this, &AAutoBattleGameMode::ReturnEquipmentFromBench);
    return Transactions->IsConfigured();
}

const FAutoBattleRoundDefinition* AAutoBattleGameMode::GetUnifiedRound(int32 Round) const
{
    const UDataTable* Table = RoundsTable.LoadSynchronous();
    return Table && Table->GetRowStruct() == FAutoBattleRoundDefinition::StaticStruct()
        ? Table->FindRow<FAutoBattleRoundDefinition>(FName(*FString::Printf(TEXT("R%d"), Round)), TEXT("Unified round"), false) : nullptr;
}

bool AAutoBattleGameMode::GrantManagedClearGold()
{
    if (bManagedDefeated || ManagedLastOutcome != TEXT("Victory") || !IsValid(MainMapShop)) return false;
    int32 Amount = 0;
    // 테이블 미지정은 기존 맵과 동일하게 0골드로 처리한다.
    if (!RoundsTable.IsNull())
    {
        const auto* Row = GetUnifiedRound(CurrentRound);
        if (!Row) { ManagedError(TEXT("Unified round row missing.")); return false; }
        Amount = Row->ClearGold;
    }
    else if (!RoundRewardsTable.IsNull())
    {
        const UDataTable* Table = RoundRewardsTable.LoadSynchronous();
        const FName RowName(*FString::Printf(TEXT("R%d"), CurrentRound));
        const FRoundClearReward* Reward = Table && Table->GetRowStruct() == FRoundClearReward::StaticStruct()
            ? Table->FindRow<FRoundClearReward>(RowName, TEXT("Round clear reward"), false) : nullptr;
        if (!Reward || Reward->ClearGold < 0)
        {
            ManagedError(FString::Printf(TEXT("Round Rewards Table requires a valid %s row and non-negative ClearGold."), *RowName.ToString()));
            return false;
        }
        Amount = Reward->ClearGold;
    }
    if (!MainMapShop->GrantRoundGold(Amount))
    {
        ManagedError(TEXT("Round clear gold could not be credited."));
        return false;
    }
    LastClearGoldAwarded = Amount;
    UE_LOG(LogTemp, Display, TEXT("ROUND_CLEAR_GOLD: round=%d amount=%d"), CurrentRound, Amount);
    return true;
}

FShopMatchState AAutoBattleGameMode::GetShopMatchState_Implementation() const
{
    EShopPhase Phase = EShopPhase::Inactive;
    if (bHeroEvolutionBlocking) return {EShopPhase::Settlement, CurrentRound, MaxBoardUnits, false};
    if (bManagedDefeated) return {Phase, CurrentRound, MaxBoardUnits, false};
    if (bManagedTestFinished) Phase = EShopPhase::Finished;
    else if (PendingShopRewardId.IsValid() && GetManagedRoundPhase() == 4) Phase = EShopPhase::RewardSelection;
    else if (CurrentPhase == EGamePhase::Preparation && bEncounterReady && bPreparationActive)
        Phase = EShopPhase::Preparation;
    else if (CurrentPhase == EGamePhase::Combat)
        Phase = bBattleResultPending ? EShopPhase::Settlement : EShopPhase::Combat;
    else if (CurrentPhase == EGamePhase::RoundClear) Phase = EShopPhase::Settlement;
    else if (CurrentPhase == EGamePhase::GameOver || CurrentPhase == EGamePhase::Victory)
        Phase = EShopPhase::Finished;
    return {Phase, CurrentRound, MaxBoardUnits, ManagedLastOutcome == TEXT("Victory"), LastClearGoldAwarded};
}

bool AAutoBattleGameMode::PrepareManagedRewardPreview(int32 CompletedRound)
{
    const int32 NextRound = CompletedRound + 1;
    if (NextRound < 2 || NextRound > 5 || !RestoreManagedUnits()) return false;
    if (RewardPreviewRound == NextRound) return true;
    if (bUseRoundEnemyFormations || !RoundsTable.IsNull())
    {
        FString Error;
        if (!PrepareManagedEnemies(NextRound, Error))
        {
            ManagedError(FString::Printf(TEXT("Round %d reward preview: %s"), NextRound, *Error));
            return false;
        }
    }
    const auto* NextDefinition = GetUnifiedRound(NextRound);
    MaxBoardUnits = NextDefinition ? NextDefinition->MaxDeployedUnits : NextRound + 1;
    RewardPreviewRound = NextRound;
    RefreshRoundDisplay();
    UE_LOG(LogTemp, Display, TEXT("REWARD_NEXT_ROUND_READY: rewardSource=R%d preview=R%d limit=%d"), CompletedRound, NextRound, MaxBoardUnits);
    return true;
}

void AAutoBattleGameMode::ManagedRewardRequested(int32 CompletedRoundNumber, FGuid RewardRequestId)
{
    if (CompletedRoundNumber != CurrentRound || GetManagedRoundPhase() != 4
        || !ManagedRequestMatches(TEXT("bAwaitingReward"), TEXT("RewardRequestId"), RewardRequestId)) return;
    if (PendingShopRewardId == RewardRequestId) return;
    if (!RoundsTable.IsNull())
    {
        const auto* Row = GetUnifiedRound(CompletedRoundNumber);
        if (!Row || !IsValid(MainMapShop)) { ManagedError(TEXT("Unified reward pool missing.")); return; }
        MainMapShop->Shop->RewardPool = Row->RewardPool;
    }
    if (!IsValid(MainMapShop) || !PrepareManagedRewardPreview(CompletedRoundNumber))
    {
        ManagedError(TEXT("Could not restore participants for rewards"));
        return;
    }
    PendingShopRewardId = RewardRequestId;
    if (!MainMapShop->OpenRewards())
    {
        PendingShopRewardId.Invalidate();
        ManagedError(TEXT("Shop could not open the requested rewards"));
        return;
    }
    // 보상 카드를 먼저 확정한다. 진화 중에는 거래 단계가 Settlement로 잠기지만 카드는 표시한다.
    if (BeginHeroEvolutionBeforeReward(CompletedRoundNumber, RewardRequestId)) return;
    StatusMessage = FString::Printf(TEXT("Round %d: choose a reward and prepare."), GetDisplayedRound());
    SetBattleHUDHiddenForResult(true);
    UE_LOG(LogTemp, Display, TEXT("MAINMAP_SHOP_REWARD_OPEN: round=%d"), CompletedRoundNumber);
}

void AAutoBattleGameMode::SetUnifiedBattleHUDActive(bool bActive)
{
    // 기존 BP/라운드 위젯은 삭제하지 않고 네이티브 HUD를 사용할 동안만 화면에서 제외한다.
    if(RoundDisplayRoot.IsValid())RoundDisplayRoot->SetVisibility(bActive?EVisibility::Collapsed:EVisibility::SelfHitTestInvisible);
    if(bActive)
    {
        const auto* Property=FindFProperty<FObjectPropertyBase>(GetClass(),TEXT("BattleHUD"));
        UUserWidget* Legacy=Property?Cast<UUserWidget>(Property->GetObjectPropertyValue_InContainer(this)):nullptr;
        if(IsValid(Legacy)&&Legacy->IsInViewport()){UnifiedLegacyHUD=Legacy;Legacy->RemoveFromParent();}
    }
    else if(bUnifiedBattleHUDActive)
    {
        if(UUserWidget* Legacy=UnifiedLegacyHUD.Get())Legacy->AddToViewport();
        UnifiedLegacyHUD.Reset();
    }
    bUnifiedBattleHUDActive=bActive;
}

void AAutoBattleGameMode::SetBattleHUDHiddenForResult(bool bHideBattleHUD)
{
    if (!bHideBattleHUD)
    {
        if (UUserWidget* Widget = HiddenBattleHUD.Get()) Widget->SetVisibility(SavedBattleHUDVisibility);
        HiddenBattleHUD.Reset();
        return;
    }
    if (HiddenBattleHUD.IsValid()) return;

    // 승리 연출과 보상 선택 중에는 메인맵 BP가 만든 기존 시작 버튼을 숨긴다.
    const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(GetClass(), TEXT("BattleHUD"));
    UUserWidget* Widget = Property ? Cast<UUserWidget>(Property->GetObjectPropertyValue_InContainer(this)) : nullptr;
    if (!IsValid(Widget)) return;
    HiddenBattleHUD = Widget;
    SavedBattleHUDVisibility = Widget->GetVisibility();
    Widget->SetVisibility(ESlateVisibility::Collapsed);
}

void AAutoBattleGameMode::ReturnEquipmentFromBench(ABattleUnitBase* Unit)
{
    if (!IsValid(MainMapShopPlacement) || !IsValid(MainMapShop)) return;
    const FGuid Id = MainMapShopPlacement->FindUnitId(Unit);
    if (Id.IsValid() && !MainMapShop->ReturnEquipmentFromBench(Id))
        UE_LOG(LogTemp, Warning, TEXT("MainMap shop could not return equipment after moving a unit to the bench."));
}
