#include "ShopTransactionManager.h"
#include "BenchManager.h"
#include "Engine/World.h"
#include "ItemManager.h"
#include "ShopManager.h"
#include "ShopMatchProgress.h"
#include "../BattleUnitBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneComponent.h"
#include "MainMapShopPlacement.h"
#include "TimerManager.h"
#include "../Audio/BattleAudioSubsystem.h"

void AShopTransactionManager::NotifyActionAudio(EBattleAudioEvent Event)
{
    OnActionAudio.Broadcast(Event);
    if(auto* Audio=UBattleAudioSubsystem::Find(this))Audio->PlayEvent(Event);
}

namespace
{
    TSet<FGuid> CaptureUnitIds(const ARosterManager& Roster)
    {
        TSet<FGuid> Ids;
        for (const FRosterUnit& Unit : Roster.GetUnits()) Ids.Add(Unit.Id);
        return Ids;
    }

    void PlayNewUnitSpawnAnimations(ARosterManager& Roster, const TSet<FGuid>& PreviousIds)
    {
        // 거래가 성공한 뒤 새로 생긴 대기석 유닛만 재생한다.
        // 기존 유닛의 승급, 즉시 소비된 합성 재료, 배치 이동에는 재생하지 않는다.
        for (const FRosterUnit& Unit : Roster.GetUnits())
        {
            if (PreviousIds.Contains(Unit.Id) || Roster.GetPosition(Unit.Id).Location != EUnitLocation::Bench) continue;
            ABattleUnitBase* Actor = IUnitPlacement::Execute_GetBattleUnit(Roster.Placement.GetObject(), Unit.Id);
            if (IsValid(Actor)) Actor->PlaySpawnAnimation();
        }
    }
}

bool AShopTransactionManager::IsConfigured() const
{
    return IsValid(Shop) && IsValid(Roster) && IsValid(Items)
        && Shop->GetWorld() == GetWorld() && Roster->GetWorld() == GetWorld() && Items->GetWorld() == GetWorld()
        && IsValid(Roster->Placement.GetObject())
        && Roster->Placement.GetObject()->GetClass()->ImplementsInterface(UUnitPlacement::StaticClass());
}

FShopMatchState AShopTransactionManager::GetMatchState() const
{
    return ReadShopMatchState(GetWorld());
}

bool AShopTransactionManager::ReturnEquipmentFromBench(FGuid UnitId)
{
    if (!CanStartRequest() || !UnitId.IsValid()) return false;
    const FShopMatchState Match = GetMatchState();
    FRosterUnit Unit;
    if (!Match.CanManageBoard() || Roster->GetPosition(UnitId).Location != EUnitLocation::Bench
        || !Roster->GetUnit(UnitId, Unit)) return false;

    TArray<FName> Equipment;
    if (!IUnitPlacement::Execute_GetUnitEquipment(Roster->Placement.GetObject(), UnitId, Equipment)) return false;
    if (Equipment.IsEmpty()) return true;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    TArray<FName> Inventory = Items->GetInventory();
    Items->PlanReturn(Inventory, Equipment);
    FRosterUnitChange Change = Roster->MakeChange(ERosterUnitEdit::Update, Unit);
    Change.bReplaceEquipment = true;
    if (!CommitChanges({ Change }, MoveTemp(Inventory), Match)) return false;
    Roster->NotifyChanged();
    return true;
}

bool AShopTransactionManager::CanStartRequest() const
{
    return IsConfigured() && !Shop->bChanging && !Roster->GetBench()->IsApplying();
}

bool AShopTransactionManager::CommitChanges(const TArray<FRosterUnitChange>& Changes, TArray<FName>&& Inventory,
    const FShopMatchState& Match)
{
    if (!Roster->GetBench()->ApplyChanges(Changes, Match)) return false;
    Roster->Commit(Changes);
    Items->Commit(MoveTemp(Inventory));
    return true;
}

bool AShopTransactionManager::ApplyMerges(TArray<FRosterUnitChange>& Changes,
    const TArray<ARosterManager::FMerge>& Merges, const FShopMatchState& Match)
{
    TArray<FName> Inventory = Items->GetInventory();
    TArray<FMergePresentation> Presentations;
    for (const ARosterManager::FMerge& Merge : Merges)
    {
        // 실패 시에는 재생하지 않는다. 재료 제거 전에 위치만 기록하고 확정 후 결과 유닛에 전달한다.
        FMergePresentation& Presentation = Presentations.AddDefaulted_GetRef();
        Presentation.ResultUnit = IUnitPlacement::Execute_GetBattleUnit(Roster->Placement.GetObject(), Merge.Kept);
        Presentation.UnspawnedMaterialCount = FMath::Max(0, 3 - Merge.Materials.Num());
        TArray<FName> Inherited;
        TArray<FUnitSkillProgress> SkillProgress;
        for (FGuid Id : Merge.Materials)
        {
            if (Id != Merge.Kept)
            {
                if (ABattleUnitBase* MaterialActor = IUnitPlacement::Execute_GetBattleUnit(Roster->Placement.GetObject(), Id);
                    IsValid(MaterialActor))
                {
                    Presentation.MaterialLocations.Add(MaterialActor->GetActorLocation());
                    if (MaterialActor->MergeMaterialVisualClass && MaterialActor->Body->GetSkeletalMeshAsset())
                        Presentation.MaterialVisuals.Add(AMergeMaterialVisual::Capture(*MaterialActor));
                }
            }
            TArray<FName> Equipped;
            if (!Roster->GetUnitEquipment(Id, Equipped)) return false;
            Inherited.Append(Equipped);

            // 재료를 제거하기 전에 현재 전투 기물의 성장 기록까지 합성 결과에 모은다.
            FRosterUnit Material;
            if (!Roster->GetUnit(Id, Material)
                || !UnitSkillProgress::Merge(SkillProgress, Material.SkillProgress, SkillProgress)) return false;
        }
        Items->LimitInheritedEquipment(Inherited, Inventory);
        FRosterUnitChange* Result = Changes.FindByPredicate([&Merge](const FRosterUnitChange& Change)
        {
            return Change.Unit.Id == Merge.Kept;
        });
        check(Result);
        Result->bReplaceEquipment = Roster->GetPosition(Merge.Kept).Location == EUnitLocation::Board;
        Result->Equipment = MoveTemp(Inherited);
        Result->Unit.SkillProgress = MoveTemp(SkillProgress);
    }
    if (!CommitChanges(Changes, MoveTemp(Inventory), Match)) return false;
    PendingMergePresentations.Append(MoveTemp(Presentations));
    return true;
}

void AShopTransactionManager::FlushMergePresentations()
{
    // 골드/상품/보상까지 갱신한 뒤 호출한다. 재료 Actor 참조는 보관하지 않는다.
    TArray<FMergePresentation> Presentations = MoveTemp(PendingMergePresentations);
    PendingMergePresentations.Reset();
    for (const FMergePresentation& Presentation : Presentations)
    {
        ABattleUnitBase* Unit = Presentation.ResultUnit.Get();
        if (IsValid(Unit) && Unit->IsAlive() && Unit->StarLevel == 2)
        {
            // 성공한 합성에만 게임 상태가 없는 외형 연출을 생성한다.
            for (FMergeMaterialVisualSnapshot Snapshot : Presentation.MaterialVisuals)
            {
                if (!Snapshot.VisualClass || !Snapshot.BodyMesh.Get()) continue;
                Snapshot.DeathDelaySeconds = Presentation.IntroSeconds;
                Snapshot.ResultUnit = Unit;
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                Params.ObjectFlags |= RF_Transient;
                if (AMergeMaterialVisual* Visual = GetWorld()->SpawnActor<AMergeMaterialVisual>(Snapshot.VisualClass, Snapshot.WorldTransform, Params))
                    Visual->InitializeVisual(Snapshot);
            }
            // 등장 모션 중에도 구매/합성은 확정된 상태다. 완성 연출의 시작만 지연한다.
            const int32 Round = GetMatchState().Round;
            auto NotifyMerged = [this, WeakUnit = Presentation.ResultUnit, Locations = Presentation.MaterialLocations,
                MissingCount = Presentation.UnspawnedMaterialCount, Round]()
            {
                ABattleUnitBase* Result = WeakUnit.Get();
                const FShopMatchState Match = GetMatchState();
                if (IsValid(Result) && Result->IsAlive() && !Result->bInCombat && Result->StarLevel == 2
                    && Match.Round == Round && Match.CanManageBoard())
                    Result->PlayMergePresentation(Locations, MissingCount);
            };
            if (Presentation.IntroSeconds > 0.f)
            {
                FTimerHandle Handle;
                GetWorld()->GetTimerManager().SetTimer(Handle,
                    FTimerDelegate::CreateWeakLambda(this, MoveTemp(NotifyMerged)), Presentation.IntroSeconds, false);
            }
            else NotifyMerged();
        }
    }
}

bool AShopTransactionManager::EnterPreparation()
{
    if (!CanStartRequest()) return false;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (Match.Phase != EShopPhase::Preparation || Match.Round <= Shop->LastPreparedRound
        || Match.DeploymentLimit < 1 || !Shop->Rewards.IsEmpty()) return false;

    TArray<FShopOffer> Offers;
    if (!Shop->IsShopLocked() && !Shop->Catalog.IsEmpty() && !Shop->GenerateOffers(Match.Round, Offers)) return false;
    if (Match.Round == 1 && Roster->bUseLiveBench && Roster->Units.IsEmpty() && !Offers.IsEmpty())
    {
        const auto IsAffordable = [this](const FShopOffer& Offer)
        {
            const FShopRoundOdds* Odds = Shop->UnifiedRoundOdds.Find(1);
            // 첫 구매 보장도 통합 DT에서 제외한 코스트를 다시 등장시키지 않는다.
            const bool bAllowedCost = !Odds || (Odds->CostWeights.IsValidIndex(Offer.Cost - 1)
                && Odds->CostWeights[Offer.Cost - 1] > 0.f);
            return bAllowedCost && !Offer.UnitId.IsNone() && Offer.Cost > 0 && Offer.Cost <= Shop->StartingGold;
        };
        if (!Offers.ContainsByPredicate(IsAffordable))
        {
            const FShopOffer* Starter = Shop->Catalog.FindByPredicate(IsAffordable);
            if (!Starter)
            {
                UE_LOG(LogTemp, Error, TEXT("The opening shop has no unit affordable with its starting gold."));
                return false;
            }
            Offers[0] = *Starter;
        }
    }
    TArray<FRosterUnitChange> Changes;
    TArray<ARosterManager::FMerge> Merges;
    Roster->PlanPendingMerges(Changes, Merges);
    if (!ApplyMerges(Changes, Merges, Match)) return false;

    Shop->CommitPreparation(Match.Round, MoveTemp(Offers));
    FlushMergePresentations();
    Roster->NotifyChanged();
    Shop->OnShopChanged.Broadcast();
    return true;
}

ETransactionResult AShopTransactionManager::GrantStartingUnit(FName UnitId)
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (Match.Phase != EShopPhase::Inactive) return ETransactionResult::WrongPhase;

    const auto Result = AddUnit(Shop->GetOfferDefinition(UnitId), 1, Match);
    if (Result == ETransactionResult::Success) Roster->NotifyChanged();
    return Result;
}

bool AShopTransactionManager::OpenRewards()
{
    if (!CanStartRequest()) return false;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (Match.Phase != EShopPhase::RewardSelection) return false;

    if (!Shop->OpenRewards(Match.Round, [this](FName Id)
    {
        FItemDefinition Item;
        return Items->GetItem(Id, Item);
    }, Items->GetRandomRewardPools())) return false;

    Shop->OnShopChanged.Broadcast();
    return true;
}

bool AShopTransactionManager::GrantKillReward(FGuid DefeatedEnemyId)
{
    if (!CanStartRequest()) return false;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    if (GetMatchState().Phase != EShopPhase::Combat || !Shop->CreditKill(DefeatedEnemyId)) return false;
    Items->TryGrantKillDrop();
    Shop->OnShopChanged.Broadcast();
    return true;
}

bool AShopTransactionManager::GrantRoundGold(int32 Amount)
{
    if (!CanStartRequest()) return false;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (Match.Phase != EShopPhase::Settlement || !Shop->CreditRoundGold(Match.Round, Amount)) return false;
    Shop->OnShopChanged.Broadcast();
    return true;
}

ETransactionResult AShopTransactionManager::RequestReroll()
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (!Match.CanTrade() || Match.Round != Shop->LastPreparedRound) return ETransactionResult::WrongPhase;

    const auto Result = Shop->Reroll(Match.Round);
    if (Result == ETransactionResult::Success) { NotifyActionAudio(EBattleAudioEvent::Reroll);Shop->OnShopChanged.Broadcast(); }
    return Result;
}

ETransactionResult AShopTransactionManager::RequestShopLock(bool bLocked)
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (!Match.CanTrade() || Match.Round != Shop->LastPreparedRound) return ETransactionResult::WrongPhase;

    Shop->SetShopLock(bLocked);
    Shop->OnShopChanged.Broadcast();
    return ETransactionResult::Success;
}

ETransactionResult AShopTransactionManager::RequestBuy(int32 Slot, int32 OfferRevision)
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (!Match.CanTrade() || Match.Round != Shop->LastPreparedRound) return ETransactionResult::WrongPhase;

    FShopOffer Offer;
    const auto Validation = Shop->ValidatePurchase(Slot, OfferRevision, Offer);
    if (Validation != ETransactionResult::Success) return Validation;

    const TSet<FGuid> PreviousIds = CaptureUnitIds(*Roster);
    const auto Result = AddUnit(Offer, 1, Match);
    if (Result != ETransactionResult::Success) return Result;

    Shop->CommitPurchase(Slot, Offer.Cost);
    NotifyActionAudio(EBattleAudioEvent::Purchase);
    PlayNewUnitSpawnAnimations(*Roster, PreviousIds);
    FlushMergePresentations();
    Roster->NotifyChanged();
    Shop->OnShopChanged.Broadcast();
    return Result;
}

bool AShopTransactionManager::GetSellQuote(FGuid UnitId, int32& Price) const
{
    Price = 0;
    if (!IsConfigured()) return false;
    const FShopMatchState Match = GetMatchState();
    if ((!Match.CanTrade() && !Match.CanManageBoard())
        || (Match.CanTrade() && Match.Round != Shop->LastPreparedRound)) return false;
    FRosterUnit Unit;
    if (!Roster->GetUnit(UnitId, Unit)) return false;
    if (const auto* Actor = IUnitPlacement::Execute_GetBattleUnit(Roster->Placement.GetObject(), UnitId))
        if (Actor->bIsPartyHero) return false;
    const EUnitLocation Location = Roster->GetPosition(UnitId).Location;
    if (Location == EUnitLocation::None || (Match.Phase == EShopPhase::Combat && Location != EUnitLocation::Bench)) return false;
    Price = Shop->GetSellValue(Unit);
    return true;
}

ETransactionResult AShopTransactionManager::RequestSell(FGuid UnitId)
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (!Match.CanTrade() && !Match.CanManageBoard()) return ETransactionResult::WrongPhase;
    if (Match.CanTrade() && Match.Round != Shop->LastPreparedRound) return ETransactionResult::WrongPhase;

    FRosterUnit Unit;
    if (!Roster->GetUnit(UnitId, Unit)) return ETransactionResult::InvalidSelection;
    if (const auto* Actor = IUnitPlacement::Execute_GetBattleUnit(Roster->Placement.GetObject(), UnitId))
        if (Actor->bIsPartyHero) return ETransactionResult::ChangeRejected;
    const EUnitLocation Location = Roster->GetPosition(UnitId).Location;
    if (Location == EUnitLocation::None) return ETransactionResult::Unavailable;
    if (Match.Phase == EShopPhase::Combat && Location != EUnitLocation::Bench) return ETransactionResult::WrongPhase;

    TArray<FName> Equipped;
    if (!Roster->GetUnitEquipment(UnitId, Equipped)) return ETransactionResult::Unavailable;
    TArray<FName> Inventory = Items->GetInventory();
    Items->PlanReturn(Inventory, Equipped);
    const TArray<FRosterUnitChange> Changes = { Roster->MakeChange(ERosterUnitEdit::Remove, Unit) };
    if (!CommitChanges(Changes, MoveTemp(Inventory), Match)) return ETransactionResult::ChangeRejected;

    Shop->CreditSale(Unit);
    NotifyActionAudio(EBattleAudioEvent::Sale);
    Roster->NotifyChanged();
    Shop->OnShopChanged.Broadcast();
    return ETransactionResult::Success;
}

ETransactionResult AShopTransactionManager::RequestReward(int32 Slot, int32 SelectionRevision)
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    {
        TGuardValue<bool> Guard(Shop->bChanging, true);
        const FShopMatchState Match = GetMatchState();
        if (Match.Phase != EShopPhase::RewardSelection) return ETransactionResult::WrongPhase;
        FRewardOffer Reward;
        if (!Shop->GetReward(Match.Round, Slot, SelectionRevision, Reward)) return ETransactionResult::InvalidSelection;

        const bool bUnitReward = Reward.Kind == ERewardKind::Unit || Reward.Kind == ERewardKind::RandomUnit;
        const TSet<FGuid> PreviousIds = bUnitReward ? CaptureUnitIds(*Roster) : TSet<FGuid>();
        if (Reward.Kind == ERewardKind::Unit || Reward.Kind == ERewardKind::RandomUnit)
        {
            const auto Result = AddUnit(Shop->GetOfferDefinition(Reward.DefinitionId), Reward.Stars, Match);
            if (Result != ETransactionResult::Success) return Result;
        }
        else if (Reward.Kind == ERewardKind::Gold)
        {
            if (Reward.GoldAmount <= 0) return ETransactionResult::InvalidSelection;
            Shop->AddGold(Reward.GoldAmount);
        }
        else if(Reward.Kind==ERewardKind::RandomItemPair)
        {
            if(Reward.ResolvedItems.Num()!=2||!Items->GrantItems(Reward.ResolvedItems))return ETransactionResult::Unavailable;
        }
        else if (Reward.Kind == ERewardKind::Item || Reward.Kind == ERewardKind::RandomItem)
        {
            if (!Items->GrantItem(Reward.DefinitionId)) return ETransactionResult::Unavailable;
        }
        else return ETransactionResult::InvalidSelection;

        Shop->CommitReward();
        NotifyActionAudio(EBattleAudioEvent::Reward);
        if (bUnitReward) PlayNewUnitSpawnAnimations(*Roster, PreviousIds);
        FlushMergePresentations();
        Roster->NotifyChanged();
        Shop->OnShopChanged.Broadcast();
    }

    OnRewardReceived.Broadcast();
    return ETransactionResult::Success;
}

ETransactionResult AShopTransactionManager::AddUnit(const FShopOffer& Offer, int32 Stars, const FShopMatchState& Match)
{
    TArray<FRosterUnitChange> Changes;
    TArray<ARosterManager::FMerge> Merges;
    const FUnitPosition FreeSlot = Roster->GetBench()->FindFreeSlot();
    const auto Plan = Roster->PlanAdmission(Offer, Stars, FreeSlot,
        Match.Phase, Changes, Merges);
    if (Plan != ETransactionResult::Success) return Plan;

    FMergeMaterialVisualSnapshot IncomingVisual;
    bool bShowIncoming = false;
    FVector IncomingLocation = FVector::ZeroVector;
    if (!Merges.IsEmpty() && FreeSlot.Location == EUnitLocation::Bench)
    {
        UMainMapShopPlacement* Placement = Cast<UMainMapShopPlacement>(Roster->Placement.GetObject());
        ABattleUnitBase* Kept = IUnitPlacement::Execute_GetBattleUnit(Roster->Placement.GetObject(), Merges[0].Kept);
        FTransform BenchTransform;
        if (IsValid(Placement) && IsValid(Kept) && Kept->MergeMaterialVisualClass
            && Kept->Body->GetSkeletalMeshAsset() && Placement->GetFreeBenchVisualTransform(FreeSlot, BenchTransform))
        {
            // 같은 종류의 1성 외형을 구매 전의 빈 칸에 표시한다. 실제 기물은 생성하지 않는다.
            IncomingVisual = AMergeMaterialVisual::Capture(*Kept);
            const FTransform VisualOffset = IncomingVisual.WorldTransform.GetRelativeTransform(Kept->GetActorTransform());
            IncomingVisual.WorldTransform = VisualOffset * BenchTransform;
            IncomingVisual.bPlaySpawnAnimation = true;
            IncomingLocation = BenchTransform.GetLocation();
            bShowIncoming = true;
        }
    }
    if (!ApplyMerges(Changes, Merges, Match)) return ETransactionResult::ChangeRejected;
    if (bShowIncoming)
    {
        // AddUnit의 즉시 합성은 1건이다. 확정된 통지에 연출 데이터만 추가한다.
        FMergePresentation& Presentation = PendingMergePresentations.Last();
        Presentation.IntroSeconds = AMergeMaterialVisual::GetSpawnSeconds(IncomingVisual);
        Presentation.MaterialLocations.Add(IncomingLocation);
        Presentation.MaterialVisuals.Add(MoveTemp(IncomingVisual));
        Presentation.UnspawnedMaterialCount = 0;
    }
    return ETransactionResult::Success;
}

ETransactionResult AShopTransactionManager::RequestEquip(FGuid UnitId, FName ItemId)
{
    return ChangeEquipment(UnitId, ItemId, {});
}

ETransactionResult AShopTransactionManager::RequestUnequip(FGuid UnitId, int32 Slot)
{
    return ChangeEquipment(UnitId, NAME_None, Slot);
}

ETransactionResult AShopTransactionManager::ChangeEquipment(FGuid UnitId, FName ItemId, TOptional<int32> UnequipSlot)
{
    if (!CanStartRequest()) return ETransactionResult::Unavailable;
    TGuardValue<bool> Guard(Shop->bChanging, true);
    const FShopMatchState Match = GetMatchState();
    if (!Match.CanManageBoard()) return ETransactionResult::WrongPhase;

    FRosterUnit Unit;
    if (!Roster->GetUnit(UnitId, Unit) || Roster->GetPosition(UnitId).Location != EUnitLocation::Board)
        return ETransactionResult::InvalidSelection;

    auto Change = Roster->MakeChange(ERosterUnitEdit::Update, Unit);
    if (!Roster->GetUnitEquipment(UnitId, Change.Equipment)) return ETransactionResult::Unavailable;
    TArray<FName> Inventory = Items->GetInventory();
    const auto Result = Items->PlanEquipmentChange(Inventory, Change.Equipment, ItemId, UnequipSlot);
    if (Result != ETransactionResult::Success) return Result;

    Change.bReplaceEquipment = true;
    if (!CommitChanges({ Change }, MoveTemp(Inventory), Match)) return ETransactionResult::ChangeRejected;
    if(!UnequipSlot.IsSet())NotifyActionAudio(EBattleAudioEvent::Equip);
    Roster->NotifyChanged();
    return ETransactionResult::Success;
}
