#include "UnitSkill.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    const FName RapidFireGlowParameter(TEXT("RapidFireGlow"));
}

void UArcherRapidFireSkill::ClearRapidFireGlow()
{
    if (UStaticMeshComponent* Weapon = RapidFireGlowWeapon.Get())
    {
        const int32 Count = FMath::Min(RapidFireOriginalMaterials.Num(), RapidFireGlowMaterials.Num());
        for (int32 Slot = 0; Slot < Count; ++Slot)
        {
            // 외부에서 새 머티리얼을 지정했다면 그 변경을 이전 값으로 덮어쓰지 않는다.
            if (RapidFireGlowMaterials[Slot] && Weapon->GetMaterial(Slot) == RapidFireGlowMaterials[Slot])
                Weapon->SetMaterial(Slot, RapidFireOriginalMaterials[Slot]);
        }
    }
    RapidFireGlowWeapon.Reset();
    RapidFireOriginalMaterials.Reset();
    RapidFireGlowMaterials.Reset();
}

void UArcherRapidFireSkill::UpdateRapidFireGlow(UStaticMeshComponent* Weapon)
{
    if (!IsValid(Weapon) || !FMath::IsFinite(RapidFireGlowStrength) || RapidFireGlowStrength <= 0.f)
    {
        ClearRapidFireGlow();
        return;
    }
    bool bRebuild = RapidFireGlowWeapon.Get() != Weapon || RapidFireOriginalMaterials.Num() != Weapon->GetNumMaterials();
    if (!bRebuild)
    {
        for (int32 Slot = 0; Slot < RapidFireOriginalMaterials.Num(); ++Slot)
        {
            UMaterialInterface* Expected = RapidFireGlowMaterials[Slot]
                ? static_cast<UMaterialInterface*>(RapidFireGlowMaterials[Slot].Get()) : RapidFireOriginalMaterials[Slot].Get();
            if (Weapon->GetMaterial(Slot) != Expected) { bRebuild = true; break; }
        }
    }
    if (bRebuild)
    {
        ClearRapidFireGlow();
        RapidFireGlowWeapon = Weapon;
        RapidFireOriginalMaterials.SetNum(Weapon->GetNumMaterials());
        RapidFireGlowMaterials.SetNum(Weapon->GetNumMaterials());
        for (int32 Slot = 0; Slot < Weapon->GetNumMaterials(); ++Slot)
        {
            UMaterialInterface* Source = Weapon->GetMaterial(Slot);
            RapidFireOriginalMaterials[Slot] = Source;
            float OriginalStrength = 0.f;
            if (!IsValid(Source) || !Source->GetScalarParameterValue(FMaterialParameterInfo(RapidFireGlowParameter), OriginalStrength)) continue;
            // 기존 MID를 재사용하면 공유 대상까지 빛나므로 정적 부모에서 독립 MID를 만든다.
            UMaterialInterface* Parent = Source;
            while (UMaterialInstanceDynamic* DynamicParent = Cast<UMaterialInstanceDynamic>(Parent)) Parent = DynamicParent->Parent;
            if (!IsValid(Parent)) continue;
            UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Weapon);
            if (!Material) continue;
            Material->CopyMaterialUniformParameters(Source);
            RapidFireGlowMaterials[Slot] = Material;
            Weapon->SetMaterial(Slot, Material);
        }
    }
    for (UMaterialInstanceDynamic* Material : RapidFireGlowMaterials)
        if (Material) Material->SetScalarParameterValue(RapidFireGlowParameter, RapidFireGlowStrength);
}
