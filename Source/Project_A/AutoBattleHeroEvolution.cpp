#include "AutoBattleGameMode.h"
#include "Skills/HeroEvolutionComponent.h"
#include "Skills/HeroGrowthPassiveSkill.h"
#include "UI/HeroEvolutionChoiceWidget.h"
#include "UI/BattleHUDSubsystem.h"
#include "BoardManager.h"
#include "Shop/ShopTransactionManager.h"
#include "Shop/ShopManager.h"
#include "Engine/World.h"

bool AAutoBattleGameMode::BeginHeroEvolutionBeforeReward(int32 Round, FGuid RequestId)
{
    if (bHeroEvolutionBlocking) return true;
    for (auto* Unit : BattleUnits)
    {
        auto* Evolution = IsValid(Unit) && Unit->bIsPartyHero ? Unit->HeroEvolution.Get() : nullptr;
        auto* Growth = Evolution ? Evolution->GetReadyGrowth() : nullptr;
        if (!Growth) continue;
        const auto Options = Evolution->GetEvolutionOptions();
        bool Valid = !Options.IsEmpty();
        for (const auto& Option : Options)
            Valid &= Option.GetRow<FUnitDefinition>(TEXT("Hero evolution options")) != nullptr && Option.RowName != Unit->UnitID;
        if (Options.Num() == 2) Valid &= Options[0].RowName != Options[1].RowName;
        if (!Valid) { ManagedError(TEXT("Hero evolution needs valid, distinct target rows in the unit table.")); return true; }
        DeferredHeroRewardId = RequestId; DeferredHeroRewardRound = Round;
        bHeroEvolutionBlocking = true; ActiveHeroEvolution = Evolution;
        if (BoardManager) BoardManager->SetInteractionLocked(TEXT("HeroEvolution"), true);
        SetBattleHUDHiddenForResult(true);
        Evolution->OnEvolutionFinished.AddUniqueDynamic(this, &AAutoBattleGameMode::HeroEvolutionFinished);
        if (Options.Num() == 1)
        {
            if (!Evolution->BeginEvolution(0)) ManagedError(TEXT("Could not begin hero evolution; check target DT row and skills."));
        }
        else
        {
            auto* Player = GetWorld()->GetFirstPlayerController();
            if (!Player || !GetWorld()->GetGameViewport()) { ManagedError(TEXT("Hero evolution choice requires a local viewport.")); return true; }
            HeroEvolutionChoice = CreateWidget<UHeroEvolutionChoiceWidget>(Player);
            HeroEvolutionChoice->Configure(*Evolution);
            HeroEvolutionChoice->Choose = [WeakThis = TWeakObjectPtr<AAutoBattleGameMode>(this)](int32 I)
            { return WeakThis.IsValid() && WeakThis->ChooseHeroEvolution(I); };
            HeroEvolutionChoice->AddToViewport(85); HeroEvolutionChoice->SetUserFocus(Player);
        }
        return true;
    }
    return false;
}
bool AAutoBattleGameMode::ChooseHeroEvolution(int32 Index)
{
    if (!bHeroEvolutionBlocking || !ActiveHeroEvolution || !ActiveHeroEvolution->BeginEvolution(Index)) return false;
    if (HeroEvolutionChoice) HeroEvolutionChoice->RemoveFromParent();
    HeroEvolutionChoice = nullptr;
    return true;
}
void AAutoBattleGameMode::HeroEvolutionFinished(ABattleUnitBase* Unit, bool bSuccess)
{
    if (!ActiveHeroEvolution || ActiveHeroEvolution->GetOwner() != Unit) return;
    ActiveHeroEvolution->OnEvolutionFinished.RemoveDynamic(this, &AAutoBattleGameMode::HeroEvolutionFinished);
    if (!bSuccess) { ManagedError(TEXT("Hero evolution failed. Reward progression is blocked.")); return; }
    bHeroEvolutionBlocking = false; ActiveHeroEvolution = nullptr;
    if (BoardManager) BoardManager->SetInteractionLocked(TEXT("HeroEvolution"), false);
    const FGuid RequestId = DeferredHeroRewardId; const int32 Round = DeferredHeroRewardRound;
    DeferredHeroRewardId.Invalidate(); DeferredHeroRewardRound = 0;
    if (PendingShopRewardId == RequestId && IsValid(MainMapShop) && MainMapShop->Shop)
    {
        // 이미 표시한 보상은 다시 추첨하지 않고 선택만 해제한다.
        StatusMessage = FString::Printf(TEXT("Round %d: choose a reward and prepare."), GetDisplayedRound());
        MainMapShop->Shop->OnShopChanged.Broadcast();
    }
    else ManagedRewardRequested(Round, RequestId);
}
