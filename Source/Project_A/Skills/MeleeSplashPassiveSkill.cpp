#include "MeleeSplashPassiveSkill.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"
#include "../BoardTile.h"

UMeleeSplashPassiveSkill::UMeleeSplashPassiveSkill()
{
    DisplayName=NSLOCTEXT("EnemySkills","MeleeSplashName","휩쓸기");
    Description=NSLOCTEXT("EnemySkills","MeleeSplashDescription","기본 공격 시 대상 양옆 두 칸의 적에게 추가 물리 피해를 입힙니다.");
}
FUnitSkillDefinition UMeleeSplashPassiveSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;Config.SkillId=TEXT("MeleeSplash");
    Config.Trigger=EUnitTrigger::BasicAttackHit;return Config;
}
void UMeleeSplashPassiveSkill::ClearExecution()
{
    SplashTiles.Reset();PendingSplash=FUnitDamageRequest();Super::ClearExecution();
}
void UMeleeSplashPassiveSkill::PrepareBasicAttackImpact(ABattleUnitBase* Target,const FUnitDamageRequest& Request)
{
    SplashTiles.Reset();
    if (!IsValid(OwnerUnit)||!IsValid(OwnerUnit->BoardManager)||!OwnerUnit->IsEnemyTarget(Target)
        ||OwnerUnit->Definition.BasicAttack.Delivery!=EUnitAttackDelivery::Melee
        ||Request.Source!=EUnitDamageSource::BasicAttack||!FMath::IsFinite(SplashAttackDamageRatio)
        ||SplashAttackDamageRatio<=0.f)return;
    const ABoardTile* Origin=OwnerUnit->CurrentTile;const ABoardTile* Front=Target->CurrentTile;
    if(!IsValid(Origin)||!IsValid(Front)||ABattleUnitBase::HexDistance(Origin,Front)!=1)return;
    const int32 Q=Front->HexQ-Origin->HexQ,R=Front->HexR-Origin->HexR;
    for(const FIntPoint Offset:{FIntPoint(Q+R,-Q),FIntPoint(-R,Q+R)})
        if(auto* Tile=OwnerUnit->BoardManager->GetTileByHex(Origin->HexQ+Offset.X,Origin->HexR+Offset.Y))SplashTiles.Add(Tile);
    PendingSplash=FUnitDamageRequest();PendingSplash.Attacker=OwnerUnit;
    PendingSplash.RawDamage=FMath::Max(0.f,OwnerUnit->FinalStats.AttackDamage)*SplashAttackDamageRatio;
    PendingSplash.Type=EUnitDamageType::Physical;PendingSplash.Source=EUnitDamageSource::Skill;
    PendingSplash.SkillId=Settings.SkillId;PendingSplash.ActionId=Request.ActionId;
    PendingSplash.TriggerDepth=Request.TriggerDepth+1;PendingSplash.TriggerChain=Request.TriggerChain;
    PendingSplash.TriggerChain.AddUnique(Settings.SkillId);
}
void UMeleeSplashPassiveSkill::OnBasicAttackLanded(const FUnitDamageResult& Result)
{
    const auto Tiles=MoveTemp(SplashTiles); // 같은 적중 알림이 재전달되어도 한 번만 적용한다.
    if(!Result.bApplied||!IsValid(OwnerUnit)||!OwnerUnit->bInCombat||!OwnerUnit->IsAlive())return;
    for(const auto& TileRef:Tiles)
    {
        const auto* Tile=TileRef.Get();auto* Target=IsValid(Tile)?Cast<ABattleUnitBase>(Tile->OccupiedUnit):nullptr;
        if(!OwnerUnit->IsEnemyTarget(Target)||Target->CurrentTile!=Tile)continue;
        FUnitDamageRequest Damage=PendingSplash;Damage.DamageId=FGuid::NewGuid();Damage.Victim=Target;
        const auto Splash=Target->ReceiveDamage(Damage);
        if(Splash.bApplied)PresentImpact(Target,Damage.ActionId);
        if(!OwnerUnit->IsAlive()||!OwnerUnit->bInCombat)break;
    }
}
