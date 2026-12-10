#include "HeroEvolutionComponent.h"
#include "HeroGrowthPassiveSkill.h"
#include "../BattleUnitBase.h"
#include "../AutoBattleGameMode.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/RosterManager.h"
#include "../Shop/MainMapShopPlacement.h"
#include "../Audio/BattleAudioSubsystem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

void UHeroEvolutionComponent::RecordParticipation(int32 SkillTotal)
{ TotalParticipations = FMath::Max(TotalParticipations, SkillTotal); }

UHeroGrowthPassiveSkill* UHeroEvolutionComponent::GetReadyGrowth() const
{
    const auto* Unit = Cast<ABattleUnitBase>(GetOwner());
    if (!Unit || !Unit->bIsPartyHero || !Unit->IsAlive() || Unit->bInCombat || bEvolving) return nullptr;
    for (auto* Skill : Unit->GetEquippedSkills())
        if (auto* Growth = Cast<UHeroGrowthPassiveSkill>(Skill))
            if (!Growth->NextUnitRow.IsNone() && Growth->IsEvolutionReady()) return Growth;
    return nullptr;
}
TArray<FDataTableRowHandle> UHeroEvolutionComponent::GetEvolutionOptions() const
{
    TArray<FDataTableRowHandle> Result;
    const auto* Unit = Cast<ABattleUnitBase>(GetOwner());
    const auto* Growth = GetReadyGrowth();
    if (!Growth || !Unit) return Result;
    FDataTableRowHandle Row;
    Row.DataTable = Unit->UnitData.DataTable;
    Row.RowName = Growth->NextUnitRow;
    Result.Add(Row);
    if (Growth->IsA<UHeroFinalGrowthPassiveSkill>())
    {
        Row.RowName = Growth->AlternateUnitRow;
        Result.Add(Row);
    }
    return Result;
}
bool UHeroEvolutionComponent::BeginEvolution(int32 Index)
{
    auto* Unit = Cast<ABattleUnitBase>(GetOwner());
    auto* Growth = GetReadyGrowth();
    const auto Options = GetEvolutionOptions();
    if (!Unit || !Growth || !Options.IsValidIndex(Index)
        || !Options[Index].GetRow<FUnitDefinition>(TEXT("Hero evolution")) || Options[Index].RowName == Unit->UnitID) return false;
    RecordParticipation(Growth->TotalParticipations);
    PendingRow = Options[Index]; PendingEffect = Growth->EvolutionEffect; PendingSound = Growth->EvolutionSound;
    EffectScale = FMath::Max(.01f, Growth->EvolutionEffectScale);
    MinimumExitSeconds = FMath::Max(0.f, Growth->TransitionDelay);
    bEvolving = true;
    // 사망 판정 없이 현재 형태의 퇴장 모션만 재생한다.
    float ExitSeconds = 0.f;
    UAnimMontage* Montage = Growth->ExitMontage ? Growth->ExitMontage.Get() : Unit->Definition.Animations.DeathMontage.Get();
    if (Montage && Unit->Body && Unit->Body->GetAnimInstance())
        ExitSeconds = Unit->Body->GetAnimInstance()->Montage_Play(Montage);
    ExitSeconds = FMath::Max(ExitSeconds, MinimumExitSeconds);
    if (ExitSeconds > 0.f)
        GetWorld()->GetTimerManager().SetTimer(EvolutionTimer, this, &UHeroEvolutionComponent::ChangeForm, ExitSeconds, false);
    else GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UHeroEvolutionComponent::ChangeForm);
    return true;
}
void UHeroEvolutionComponent::ChangeForm()
{
    auto* Unit = Cast<ABattleUnitBase>(GetOwner());
    FString Error;
    if (!Unit || !Unit->TransformForEvolution(PendingRow, Error))
    {
        UE_LOG(LogTemp, Error, TEXT("Hero evolution failed: %s"), *Error);
        FinishEvolution(false); return;
    }
    for (auto* Skill : Unit->GetEquippedSkills())
        if (auto* Growth = Cast<UHeroGrowthPassiveSkill>(Skill)) Growth->TotalParticipations = TotalParticipations;
    // 로스터 ID와 아이템 맵은 유지하고 종류/능력치/스킬 기록만 새 행으로 갱신한다.
    if (auto* Mode = GetWorld()->GetAuthGameMode<AAutoBattleGameMode>())
        if (Mode->MainMapShop && Mode->MainMapShop->Roster)
            if (auto* Placement = Cast<UMainMapShopPlacement>(Mode->MainMapShop->Roster->Placement.GetObject()))
                if (!Placement->RefreshEvolvedUnit(Unit)) { FinishEvolution(false); return; }
    if (PendingEffect)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PendingEffect, Unit->GetActorLocation(), Unit->GetActorRotation(), FVector(EffectScale));
    if (PendingSound)
        if (auto* Audio = UBattleAudioSubsystem::Find(this)) Audio->PlayUI(PendingSound);
    const float EnterSeconds = Unit->PlaySpawnAnimation();
    if (EnterSeconds > 0.f)
        GetWorld()->GetTimerManager().SetTimer(EvolutionTimer,
            FTimerDelegate::CreateUObject(this, &UHeroEvolutionComponent::FinishEvolution, true), EnterSeconds, false);
    else FinishEvolution(true);
}
void UHeroEvolutionComponent::FinishEvolution(bool bSuccess)
{
    bEvolving = false; PendingEffect = nullptr; PendingSound = nullptr;
    OnEvolutionFinished.Broadcast(Cast<ABattleUnitBase>(GetOwner()), bSuccess);
}
void UHeroEvolutionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearAllTimersForObject(this);
    bEvolving = false; OnEvolutionFinished.Clear(); Super::EndPlay(Reason);
}
