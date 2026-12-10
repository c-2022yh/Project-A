#include "HeroGrowthPassiveSkill.h"
#include "../BattleUnitBase.h"
#include "HeroEvolutionComponent.h"
#include "HeroStrikeSkill.h"
#include "Components/StaticMeshComponent.h"

UHeroGrowthPassiveSkill::UHeroGrowthPassiveSkill()
{
    Settings.SkillId = TEXT("HeroGrowth");
    Settings.Trigger = EUnitTrigger::Kill;
    Settings.Target = EUnitSkillTarget::Self;
    DisplayName = FText::FromString(TEXT("용사의 성장"));
    Description = FText::FromString(TEXT("적 처치에 관여하며 성장합니다. 조건을 달성하면 전투 종료 후 용사로 진화합니다."));
}

FUnitSkillDefinition UHeroGrowthPassiveSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("HeroGrowth");
    Config.Trigger = EUnitTrigger::Kill;
    Config.Target = EUnitSkillTarget::Self;
    return Config;
}

bool UHeroGrowthPassiveSkill::IsEvolutionReady() const
{
    const int32 Count = OwnerUnit && OwnerUnit->HeroEvolution && !NextUnitRow.IsNone()
        ? FMath::Max(TotalParticipations, OwnerUnit->HeroEvolution->TotalParticipations) : TotalParticipations;
    return !bEvolved && RequiredParticipations > 0 && Count >= RequiredParticipations;
}

FUnitSkillProgress UHeroGrowthPassiveSkill::CapturePersistentProgress() const
{
    FUnitSkillProgress State;
    State.SkillId = BuildSettings().SkillId;
    State.SkillClass = IsA<UHeroFinalGrowthPassiveSkill>() ? UHeroFinalGrowthPassiveSkill::StaticClass() : UHeroGrowthPassiveSkill::StaticClass();
    State.Counters.Add(TEXT("Participations"), FMath::Max(0, TotalParticipations));
    if (bEvolved) State.Flags.Add(TEXT("Evolved"));
    return State;
}

bool UHeroGrowthPassiveSkill::CanRestorePersistentProgress(const FUnitSkillProgress& State) const
{
    const int32* Count = State.Counters.Find(TEXT("Participations"));
    const auto Expected = CapturePersistentProgress();
    return State.SkillId == Expected.SkillId && State.SkillClass == Expected.SkillClass
        && State.Counters.Num() == 1 && Count && *Count >= 0
        && (State.Flags.IsEmpty() || (State.Flags.Num() == 1 && State.Flags.Contains(TEXT("Evolved"))));
}

bool UHeroGrowthPassiveSkill::RestorePersistentProgress(const FUnitSkillProgress& State)
{
    if (!CanRestorePersistentProgress(State)) return false;
    TotalParticipations = FMath::Max(TotalParticipations, State.Counters.FindChecked(TEXT("Participations")));
    if (bEvolved || !State.Flags.Contains(TEXT("Evolved"))) return false;
    bEvolved = true;
    return true;
}

bool UHeroGrowthPassiveSkill::AdvancePreparation()
{
    if (!NextUnitRow.IsNone()) return false; // 진화 컴포넌트가 보상 창 이전에 처리한다.
    if (!IsEvolutionReady()) return false;
    bEvolved = true;
    return true;
}

void UHeroGrowthPassiveSkill::ApplyPersistentVisuals()
{
    if (!bEvolved || !EvolvedWeaponMaterial || !IsValid(OwnerUnit)) return;
    UStaticMeshComponent* Weapon = OwnerUnit->MainHand;
    if (IsValid(Weapon) && WeaponMaterialSlot >= 0 && WeaponMaterialSlot < Weapon->GetNumMaterials())
        Weapon->SetMaterial(WeaponMaterialSlot, EvolvedWeaponMaterial);
}

USkeletalMesh* UHeroGrowthPassiveSkill::GetPersistentBodyMeshOverride() const
{
    return bEvolved ? EvolvedSkeletalMesh.Get() : nullptr;
}

bool UHeroGrowthPassiveSkill::MergePersistentProgress(const FUnitSkillProgress& Kept, const FUnitSkillProgress& Material, FUnitSkillProgress& Out) const
{
    if (!CanRestorePersistentProgress(Kept) || !CanRestorePersistentProgress(Material)) return false;
    Out = Kept;
    Out.Counters[TEXT("Participations")] = FMath::Max(Kept.Counters.FindChecked(TEXT("Participations")), Material.Counters.FindChecked(TEXT("Participations")));
    if (Material.Flags.Contains(TEXT("Evolved"))) Out.Flags.Add(TEXT("Evolved"));
    return true;
}

void UHeroGrowthPassiveSkill::OnKillParticipation(ABattleUnitBase* DefeatedUnit, const FUnitDamageRequest* KillingDamage)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || !IsValid(DefeatedUnit) || !DefeatedUnit->bIsDead
        || DefeatedUnit->TeamType == OwnerUnit->TeamType || DefeatedUnit->GetWorld() != OwnerUnit->GetWorld()) return;
    // 기물 자신이 먼저 사망했어도 같은 전투 중 아군이 마무리한 관여는 인정한다.
    int32 Credit = 1;
    // 액티브 자신의 직접 피해로 막타를 냈을 때만 시전 시점의 보너스를 사용한다.
    // Die의 사망 알림 전에 총 횟수를 한 번 반영하므로 라운드 종료/중복 Kill 트리거에도 유실·중복되지 않는다.
    if (KillingDamage && KillingDamage->Attacker == OwnerUnit && KillingDamage->Source == EUnitDamageSource::Skill
        && KillingDamage->TriggerDepth == 0)
        for (const auto* Skill : OwnerUnit->GetEquippedSkills())
            if (const auto* Strike = Cast<UHeroStrikeSkill>(Skill))
                if (Strike->Settings.SkillId == KillingDamage->SkillId)
                    Credit = Strike->GetKillParticipationCredit(KillingDamage->ActionId);
    TotalParticipations = static_cast<int32>(FMath::Min<int64>(MAX_int32, static_cast<int64>(TotalParticipations) + Credit));
    if (!NextUnitRow.IsNone() && OwnerUnit->HeroEvolution) OwnerUnit->HeroEvolution->RecordParticipation(TotalParticipations);
}

UHeroFinalGrowthPassiveSkill::UHeroFinalGrowthPassiveSkill()
{
    Settings.SkillId = TEXT("HeroFinalGrowth");
    DisplayName = FText::FromString(TEXT("용사의 각성"));
    Description = FText::FromString(TEXT("용사가 더 많은 적의 처치에 관여하여 더욱 강해집니다. 조건을 달성하면 흑기사 또는 룬 검사로 최종 진화할 수 있습니다."));
}
FUnitSkillDefinition UHeroFinalGrowthPassiveSkill::BuildSettings() const
{
    auto Config = UHeroGrowthPassiveSkill::BuildSettings(); Config.SkillId = TEXT("HeroFinalGrowth"); return Config;
}

bool UHeroGrowthPassiveSkill::ShouldActivate_Implementation(EUnitTrigger Event, const FUnitDamageRequest& Context, const FUnitDamageResult& Result)
{
    // 마지막 일격용 Kill 트리거와 이중 집계하지 않는다. 처치 관여 native 알림만 사용한다.
    return false;
}
