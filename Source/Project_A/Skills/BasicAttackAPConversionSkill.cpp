#include "BasicAttackAPConversionSkill.h"
#include "../BattleUnitBase.h"

UBasicAttackAPConversionSkill::UBasicAttackAPConversionSkill()
{
    DisplayName=NSLOCTEXT("UnitSkills","BasicAttackAPConversionName","마력 공격");
    Description=NSLOCTEXT("UnitSkills","BasicAttackAPConversionDescription","기본 공격이 주문력 계수의 마법 피해로 전환됩니다.\n평타 피해: <magic>{DAMAGE:0}</>\n주문력 계수: <magic>{AP_RATIO}%</>");
    bAppendAutomaticTooltipStats=false;
}
float UBasicAttackAPConversionSkill::GetBasicAttackAPRatio() const
{
    const float Ratio=IsValid(OwnerUnit)&&OwnerUnit->StarLevel==2?TwoStarAPRatio:OneStarAPRatio;
    return FMath::IsFinite(Ratio)?FMath::Max(0.f,Ratio):0.f;
}
FUnitSkillDefinition UBasicAttackAPConversionSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;Config.SkillId=TEXT("BasicAttackAPConversion");
    Config.Trigger=EUnitTrigger::BasicAttackHit;
    // Effects는 툴팁의 계산값용이다. 피해는 별도 스킬 실행 없이 원래 평타 요청에서 변환한다.
    FUnitSkillEffect Effect;Effect.Kind=EUnitEffectKind::Damage;Effect.DamageType=EUnitDamageType::Magical;
    Effect.AbilityPowerRatio=OneStarAPRatio;Effect.TwoStarBaseValue=0.f;
    Config.Effects.Add(Effect);return Config;
}
void UBasicAttackAPConversionSkill::CustomizeEffectValues(TArray<float>& Values) const
{
    if(!IsValid(OwnerUnit)||Values.IsEmpty())return;
    const float AP=OwnerUnit->FinalStats.AbilityPower;
    Values[0]=(FMath::IsFinite(AP)?FMath::Max(0.f,AP):0.f)*GetBasicAttackAPRatio();
}
void UBasicAttackAPConversionSkill::ModifyBasicAttackRelease(float,float,FUnitDamageRequest& Damage) const
{
    if(!IsValid(OwnerUnit)||Damage.Source!=EUnitDamageSource::BasicAttack)return;
    const float AP=OwnerUnit->FinalStats.AbilityPower;
    Damage.RawDamage=(FMath::IsFinite(AP)?FMath::Max(0.f,AP):0.f)*GetBasicAttackAPRatio();
    Damage.Type=EUnitDamageType::Magical;
    Damage.SkillId=Settings.SkillId;
    // 원래 평타의 치명타·공격 측 배율·DamageId를 유지한다. 비행 중 AP 변경은 이미 발사한 탄에 적용하지 않는다.
}
