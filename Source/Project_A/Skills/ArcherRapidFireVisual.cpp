#include "UnitSkill.h"
#include "../BattleUnitBase.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

void UArcherRapidFireSkill::ResetRuntime()
{
    ClearRapidFireVisual();
    Super::ResetRuntime();
}

void UArcherRapidFireSkill::ClearRapidFireVisual()
{
    ClearRapidFireGlow();
    if (UNiagaraComponent* Effect = RapidFireVisual.Get())
    {
        if (IsValid(OwnerUnit) && !OwnerUnit->bInCombat && OwnerUnit->IsAlive())
        {
            Effect->SetAutoDestroy(true);
            Effect->Deactivate();
        }
        else Effect->DestroyComponent();
    }
    RapidFireVisual.Reset();
    RapidFireVisualEffectIds.Reset();
    if (IsValid(OwnerUnit))
    {
        OwnerUnit->OnStatsChanged.RemoveDynamic(this, &UArcherRapidFireSkill::RefreshRapidFireVisual);
        OwnerUnit->OnUnitDied.RemoveDynamic(this, &UArcherRapidFireSkill::RefreshRapidFireVisual);
    }
}

void UArcherRapidFireSkill::RefreshRapidFireVisual(ABattleUnitBase* Unit)
{
    if (Unit != OwnerUnit) return;
    const bool bHasBuff = IsValid(Unit) && Unit->bInCombat && Unit->IsAlive()
        && Unit->ActiveModifiers.ContainsByPredicate([this](const FUnitTimedModifier& Effect)
        {
            return Effect.RemainingSeconds > 0.f && RapidFireVisualEffectIds.Contains(Effect.EffectId);
        });
    if (!bHasBuff)
    {
        ClearRapidFireVisual();
        return;
    }
    // 실제 궁수 DT는 왼손(OffHand)에 활을 장착한다. 비어 있는 MainHand에 붙이지 않는다.
    // 다른 구성의 궁수는 오른손 무기를 사용할 수 있으므로 메시가 있는 손으로 선택한다.
    UStaticMeshComponent* Weapon = IsValid(Unit->OffHand) && Unit->OffHand->GetStaticMesh()
        ? Unit->OffHand.Get() : Unit->MainHand.Get();
    if (!IsValid(Weapon) || !Weapon->GetStaticMesh()) return;
    // 발광은 Niagara 에셋 지정 여부와 독립적이다. 활만 빛나게 하는 구성도 허용한다.
    UpdateRapidFireGlow(Weapon);
    // 능력치 변경/버프 갱신 시 기존 입자를 처음부터 재생하거나 중복 생성하지 않는다.
    if (!IsValid(RapidFireEffectSystem) || RapidFireVisual.IsValid()) return;
    // Bow_L 같은 몸체의 장착 소켓은 활 메시 자체의 소켓이 아니다.
    // 선택한 무기에 없는 소켓이면 무기 원점에 붙이고 로컬 Offset으로 위치를 조절한다.
    const FName Socket = !RapidFireSocketName.IsNone() && Weapon->DoesSocketExist(RapidFireSocketName)
        ? RapidFireSocketName : NAME_None;
    UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(RapidFireEffectSystem,
        Weapon, Socket, RapidFireEffectOffset, FRotator::ZeroRotator,
        EAttachLocation::KeepRelativeOffset, false, true);
    if (Effect)
    {
        Effect->SetRelativeScale3D(RapidFireEffectScale);
        RapidFireVisual = Effect;
    }
}
