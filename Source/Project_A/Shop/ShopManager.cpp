#include "ShopManager.h"
#include "ShopOdds.h"
#include "../UnitTypes.h"
#include "Engine/DataTable.h"


namespace
{
int32 DrawWeightedIndex(const TArray<double>& Weights)
{
    double Total = 0;
    for (double Weight : Weights) Total += Weight;
    if (Total <= 0) return INDEX_NONE;

    double Ticket = FMath::FRand() * Total;
    for (int32 Index = 0; Index < Weights.Num(); ++Index)
    {
        if (Weights[Index] <= 0) continue;
        if (Ticket < Weights[Index]) return Index;
        Ticket -= Weights[Index];
    }
    return Weights.FindLastByPredicate([](double Weight) { return Weight > 0; });
}

double ValidWeight(float Weight)
{
    return FMath::IsFinite(Weight) && Weight > 0 ? Weight : 0;
}
}

AShopManager::AShopManager()
{
    Offers.SetNum(ShopSlots);
}

void AShopManager::ConfigureCatalogFromUnits(const UDataTable* Table)
{
    if (!Table || Table->GetRowStruct() != FUnitDefinition::StaticStruct()) return;
    Catalog.RemoveAll([Table](const FShopOffer& Offer)
    {
        const FUnitDefinition* Unit = Table->FindRow<FUnitDefinition>(Offer.UnitId, TEXT("Shop catalog"), false);
        return Offer.UnitId.IsNone() || Offer.Cost <= 0 || !Unit || Unit->bExcludeFromShop;
    });
    if (Catalog.IsEmpty())
    {
        for (FName Row : Table->GetRowNames())
        {
            const FUnitDefinition* Unit = Table->FindRow<FUnitDefinition>(Row, TEXT("Shop catalog"), false);
            if (Unit && !Unit->bExcludeFromShop && Unit->Cost >= 1 && Unit->Cost <= 5)
                Catalog.Add({Row, FText::FromName(Row), Unit->Cost});
        }
    }
    // 직접 지정한 후보의 가격은 유지하고 표시 이름만 DT에 맞춘다.
    for (FShopOffer& Offer : Catalog)
        if (const FUnitDefinition* Unit = Table->FindRow<FUnitDefinition>(Offer.UnitId, TEXT("Shop display name"), false))
            Offer.Label = Unit->DisplayName.IsEmpty() ? FText::FromName(Offer.UnitId) : Unit->DisplayName;
}

void AShopManager::AddGold(int64 Amount)
{
    Gold = static_cast<int32>(FMath::Clamp<int64>(Gold + Amount, 0, MAX_int32));
}

bool AShopManager::CreditKill(FGuid DefeatedEnemyId)
{
    if (!DefeatedEnemyId.IsValid() || RewardedKills.Contains(DefeatedEnemyId))
        return false;

    RewardedKills.Add(DefeatedEnemyId);
    AddGold(FMath::Max(0, KillGold));
    if (FMath::FRand() < BonusKillGoldChance) AddGold(FMath::Max(0, BonusKillGold));

    return true;
}

bool AShopManager::CreditRoundGold(int32 Round, int32 Amount)
{
    if (Round <= LastRoundGoldAward || Amount < 0) return false;
    LastRoundGoldAward = Round;
    AddGold(Amount);
    return true;
}

ETransactionResult AShopManager::ValidatePurchase(int32 Slot, int32 Revision, FShopOffer& Offer) const
{
    if (Revision != ShopRevision || !Offers.IsValidIndex(Slot) || Offers[Slot].UnitId.IsNone() || Offers[Slot].Cost <= 0)
        return ETransactionResult::InvalidSelection;
    Offer = Offers[Slot];
    return Gold >= Offer.Cost ? ETransactionResult::Success : ETransactionResult::InsufficientGold;
}

ETransactionResult AShopManager::Reroll(int32 Round)
{
    if (Gold < RerollCost) return ETransactionResult::InsufficientGold;
    TArray<FShopOffer> NextOffers;
    if (!GenerateOffers(Round, NextOffers)) return ETransactionResult::Unavailable;
    AddGold(-RerollCost);
    Offers = MoveTemp(NextOffers);
    ++ShopRevision;
    return ETransactionResult::Success;
}

void AShopManager::SetShopLock(bool bLocked)
{
    bShopLocked = bLocked;
}

bool AShopManager::OpenRewards(int32 Round, TFunctionRef<bool(FName)> IsItemValid, const FRandomItemRewardPools& RandomItemPools)
{
    if (Round <= LastRewardRound || !Rewards.IsEmpty()) return false;
    TArray<FRewardOffer> Drawn;
    if (!GenerateRewards(Drawn, IsItemValid, RandomItemPools)) return false;
    Rewards = MoveTemp(Drawn);
    LastRewardRound = Round;
    ++RewardRevision;
    return true;
}

bool AShopManager::GetReward(int32 Round, int32 Slot, int32 Revision, FRewardOffer& Reward) const
{
    if (Round != LastRewardRound || Revision != RewardRevision || !Rewards.IsValidIndex(Slot)) return false;
    Reward = Rewards[Slot];
    return true;
}

void AShopManager::CommitReward()
{
    Rewards.Reset();
}
FShopOffer AShopManager::GetOfferDefinition(FName UnitId) const
{
    const FShopOffer* Offer = Catalog.FindByPredicate([UnitId](const FShopOffer& Entry)
    {
        return Entry.UnitId == UnitId && !UnitId.IsNone() && Entry.Cost > 0;
    });
    return Offer ? *Offer : FShopOffer();
}

bool AShopManager::GenerateOffers(int32 Round, TArray<FShopOffer>& NewOffers) const
{
    NewOffers.Init(FShopOffer(), ShopSlots);
    const FShopRoundOdds* Odds = UnifiedRoundOdds.Find(Round);
    if (!Odds && ShopOdds) Odds = ShopOdds->Rounds.Find(Round);
    TMap<int32, TArray<const FShopOffer*>> OffersByCost;
    TSet<FName> Included;
    for (const FShopOffer& Offer : Catalog)
    {
        if (Offer.UnitId.IsNone() || Offer.Cost <= 0 || Included.Contains(Offer.UnitId)) continue;
        Included.Add(Offer.UnitId);
        OffersByCost.FindOrAdd(Offer.Cost).Add(&Offer);
    }
    TArray<int32> Costs;
    OffersByCost.GetKeys(Costs);
    Costs.Sort();
    TArray<double> Weights;
    for (int32 Cost : Costs)
    {
        Weights.Add(!Odds ? 1.0 : Odds->CostWeights.IsValidIndex(Cost - 1) ? ValidWeight(Odds->CostWeights[Cost - 1]) : 0.0);
    }
    for (FShopOffer& Slot : NewOffers)
    {
        const int32 Index = DrawWeightedIndex(Weights);
        if (Index == INDEX_NONE) return false;
        const auto& Candidates = OffersByCost.FindChecked(Costs[Index]);
        Slot = *Candidates[FMath::RandHelper(Candidates.Num())];
    }
    return true;
}

TArray<FShopOffer> AShopManager::GetRandomRewardCandidates(int32 Cost) const
{
    TArray<FShopOffer> Candidates;
    TSet<FName> Included;
    if (Cost < 1 || Cost > 5) return Candidates;
    for (const FShopOffer& Offer : Catalog)
    {
        if (Offer.UnitId.IsNone() || Offer.Cost != Cost || Included.Contains(Offer.UnitId)) continue;
        Included.Add(Offer.UnitId);
        Candidates.Add(Offer);
    }
    return Candidates;
}

bool AShopManager::IsRewardValid(const FRewardOffer& Reward, TFunctionRef<bool(FName)> IsItemValid,
    const FRandomItemRewardPools& RandomItemPools) const
{
    if (ValidWeight(Reward.Weight) <= 0) return false;
    switch (Reward.Kind)
    {
        case ERewardKind::Unit:
            return Reward.Stars >= 1 && Reward.Stars <= 2 && !GetOfferDefinition(Reward.DefinitionId).UnitId.IsNone();
        case ERewardKind::RandomUnit:
            return Reward.Stars >= 1 && Reward.Stars <= 2 && !GetRandomRewardCandidates(Reward.UnitCost).IsEmpty();
        case ERewardKind::Gold: return Reward.GoldAmount > 0;
        case ERewardKind::Item: return IsItemValid(Reward.DefinitionId);
        case ERewardKind::RandomItem:
        case ERewardKind::RandomItemPair:
        {
            const TArray<FName>* Items=RandomItemPools.Find(Reward.ItemRarity);
            return Items&&Items->ContainsByPredicate([&IsItemValid](FName Id)
                { return !Id.IsNone() && IsItemValid(Id); });
        }
        default: return false;
    }
}

bool AShopManager::GenerateRewards(TArray<FRewardOffer>& NewRewards, TFunctionRef<bool(FName)> IsItemValid,
    const FRandomItemRewardPools& RandomItemPools) const
{
    FRandomItemRewardPools Items;
    for(const auto& Pool:RandomItemPools)
        for(FName Id:Pool.Value)
            if(!Id.IsNone()&&IsItemValid(Id))Items.FindOrAdd(Pool.Key).AddUnique(Id);
    TArray<FRewardOffer> Candidates;
    TArray<double> Weights;
    for (const FRewardOffer& Reward : RewardPool)
    {
        if (!IsRewardValid(Reward, IsItemValid, Items)) continue;
        Candidates.Add(Reward);
        Weights.Add(Reward.Weight);
    }
    for (int32 Slot = 0; Slot < RewardSlots; ++Slot)
    {
        const int32 Index = DrawWeightedIndex(Weights);
        if (Index == INDEX_NONE) return false;
        FRewardOffer Drawn = Candidates[Index];
        if (Drawn.Kind == ERewardKind::RandomUnit)
        {
            const TArray<FShopOffer> Units = GetRandomRewardCandidates(Drawn.UnitCost);
            // 카드 생성 시 결과를 고정한다. 벤치가 가득 차 수령을 재시도해도 다시 추첨하지 않는다.
            Drawn.DefinitionId = Units[FMath::RandHelper(Units.Num())].UnitId;
            // 설정은 랜덤 풀로 유지하고, 생성한 카드는 실제 유닛의 이름과 초상화를 표시한다.
            Drawn.Kind = ERewardKind::Unit;
        }
        else if (Drawn.Kind == ERewardKind::RandomItem || Drawn.Kind == ERewardKind::RandomItemPair)
        {
            // 결과는 생성 시 고정하고, 등급/수량에 따라 공개 또는 미공개 카드로 표시한다.
            const TArray<FName>& Pool=Items.FindChecked(Drawn.ItemRarity);
            if(Drawn.Kind==ERewardKind::RandomItemPair)
            {
                Drawn.DefinitionId=NAME_None;Drawn.ResolvedItems.Reset();
                for(int32 ItemIndex=0;ItemIndex<2;++ItemIndex)Drawn.ResolvedItems.Add(Pool[FMath::RandHelper(Pool.Num())]);
            }
            else
            {
                Drawn.DefinitionId = Pool[FMath::RandHelper(Pool.Num())];
                // 일반 1개만 미리 공개한다. 희귀 1개는 선택 전까지 랜덤 카드로 유지한다.
                if(Drawn.ItemRarity==EItemRarity::Common)Drawn.Kind = ERewardKind::Item;
            }
        }
        NewRewards.Add(Drawn);
        Weights[Index] = 0;
    }
    return true;
}

void AShopManager::CommitPurchase(int32 Slot, int32 Cost)
{
    AddGold(-Cost);
    Offers[Slot] = FShopOffer();
}

void AShopManager::CreditSale(const FRosterUnit& Unit)
{
    AddGold(GetSellValue(Unit));
}

int32 AShopManager::GetSellValue(const FRosterUnit& Unit) const
{
    const double Rate = ValidWeight(Unit.Stars == 2 ? TwoStarRefundRate : OneStarRefundRate);
    // 2성은 1성 세 개의 가격을 기준으로 한다. 1코스트만 손실 없이 팔 수 있다.
    const double BaseSale=Unit.Stars==2?Unit.BaseCost*3.0-(Unit.BaseCost>1?1.0:0.0):Unit.BaseCost;
    return FMath::FloorToInt(FMath::Clamp(BaseSale * Rate, 0.0, static_cast<double>(MAX_int32)));
}

void AShopManager::CommitPreparation(int32 Round, TArray<FShopOffer>&& NextOffers)
{
    if (LastPreparedRound == 0) Gold = FMath::Max(0, StartingGold);
    LastPreparedRound = Round;
    RewardedKills.Reset();
    if (!bShopLocked)
    {
        NextOffers.SetNum(ShopSlots);
        Offers = MoveTemp(NextOffers);
        ++ShopRevision;
    }
}
