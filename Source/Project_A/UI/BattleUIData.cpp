#include "BattleUIData.h"
#include "SkillTooltipFormatter.h"
#include "../Skills/SpellbladeSkills.h"
#include "../Skills/MeleeSplashPassiveSkill.h"
#include "../BattleUnitBase.h"
#include "../Skills/UnitSkill.h"
#include "../Skills/HeroStrikeSkill.h"
#include "../Skills/HeroGrowthPassiveSkill.h"
#include "../Skills/BerserkerRageSkill.h"
#include "../Skills/RaiderAmbushSkill.h"
#include "../Skills/PaladinGuardianOathSkill.h"
#include "../Skills/PriestHealingLightSkill.h"
#include "../Skills/ImperialBlessingSkill.h"
#include "../Skills/BlackfeatherArrowRainSkill.h"
#include "../Skills/ThunderMageLightningSkill.h"
#include "../Skills/ShamanWeakeningCurseSkill.h"
#include "../Shop/ShopTypes.h"

namespace BattleUIData
{
    FUnitStats BaseStatsForDisplay(const ABattleUnitBase* Unit)
    {
        FUnitStats Base=Unit?Unit->Definition.BaseStats:FUnitStats();
        if(Unit){Base.MaxHealth*=UnitProgression::StatMultiplier(Unit->StarLevel);Base.AttackDamage*=UnitProgression::StatMultiplier(Unit->StarLevel);}
        return Base;
    }
    struct FSkillFallback { const TCHAR* Name; const TCHAR* Detail; };
    static FSkillFallback Fallback(FName Id)
    {
        static const TMap<FName,FSkillFallback> Data={
            {TEXT("KnightShield"),{TEXT("방패 들기"),TEXT("자신에게 보호막을 부여합니다.")}},
            {TEXT("Fireball"),{TEXT("화염구"),TEXT("화염구를 발사해 대상과 주변 적에게 마법 피해를 입힙니다.")}},
            {TEXT("RapidFire"),{TEXT("속사"),TEXT("일정 시간 공격 속도가 증가합니다.")}},
            {TEXT("HeroStrike"),{TEXT("내려찍기"),TEXT("강력한 내려찍기로 물리 피해를 주고 실제 체력 피해의 일부를 회복합니다. 진화 시 타격이 강화됩니다.")}},
            {TEXT("HeroGrowth"),{TEXT("용사의 성장"),TEXT("전투 중 성장 조건을 달성하면 진화합니다.")}},
            {TEXT("HeroAreaStrike"),{TEXT("충격의 내려찍기"),TEXT("현재 적과 주변 적에게 공격력 비례 물리 피해와 주문력 비례 마법 피해를 줍니다. 주 대상에게 준 실제 체력 피해 일부를 회복합니다.")}},
            {TEXT("HeroFinalGrowth"),{TEXT("용사의 각성"),TEXT("더 많은 적의 처치에 관여하여 성장합니다. 전투 종료 후 흑기사 또는 룬 검사로 최종 진화합니다.")}},
            {TEXT("RaiderAmbush"),{TEXT("급습"),TEXT("그림자로 사라졌다가 대상 근처에 나타나 강한 일격을 가합니다.")}},
            {TEXT("BerserkerRage"),{TEXT("광전사"),TEXT("잃은 체력에 따라 공격 속도가 증가하며 기본 공격으로 준 실제 체력 피해의 일부를 회복합니다.")}},
            {TEXT("BarbarianGroundSlam"),{TEXT("대지 강타"),TEXT("정면과 양옆의 적에게 물리 피해를 입힙니다.")}},
            {TEXT("ShamanWeakeningCurse"),{TEXT("쇠약의 저주"),TEXT("적 최대 두 명에게 지속 마법 피해를 주고 마법 저항력을 감소시킵니다.")}},
            {TEXT("PriestHealingLight"),{TEXT("치유의 빛"),TEXT("체력이 낮은 아군을 치유합니다.")}},
            {TEXT("IronwallGuard"),{TEXT("굳건한 방어"),TEXT("자신이 받는 피해를 일정 시간 감소시킵니다.")}},
            {TEXT("PaladinGuardianOath"),{TEXT("수호의 서약"),TEXT("자신과 가까운 아군 한 명에게 보호막을 부여합니다.")}},
            {TEXT("BlackfeatherArrowRain"),{TEXT("검은깃 화살비"),TEXT("적이 밀집한 범위에 화살비를 내려 방어력을 감소시키고 물리 피해를 입힙니다.")}},
            {TEXT("ImperialBlessing"),{TEXT("전투의 축복"),TEXT("아군 전체의 공격력과 주문력을 강화하고 지속적으로 체력을 회복시킵니다.")}},
            {TEXT("ThunderMageLightning"),{TEXT("낙뢰"),TEXT("대상에게 마법 피해를 입히고 기절시킵니다.")}},
            {TEXT("SpearmanPiercingThrust"),{TEXT("관통 찌르기"),TEXT("정면의 적과 그 뒤 한 칸의 적을 관통하여 물리 피해를 입힙니다.")}},
        {TEXT("DarkKnightJudgment"),{TEXT("단죄"),TEXT("시전 시 주문력에 비례한 보호막을 얻습니다. 정면과 양옆의 적에게 물리 피해를 입히고 기절시키며, 자신을 공격하도록 도발합니다.")}},
            {TEXT("AssassinShadowStrike"),{TEXT("그림자 습격"),TEXT("그림자로 사라져 먼 적에게 접근한 뒤 공격합니다.")}},
            {TEXT("BishopVictoryBlessing"),{TEXT("승리의 축복"),TEXT("아군 전체에게 강화 효과를 부여합니다.")}},
            {TEXT("Elementalist"),{TEXT("원소 마법"),TEXT("원소 마법으로 적을 공격합니다. 진화와 현재 형태에 따라 사용 효과가 달라집니다.")}},
            {TEXT("SniperPrecisionShot"),{TEXT("정밀 사격"),TEXT("주기적으로 강화된 기본 공격을 발사합니다.")}},
            {TEXT("SpellbladeCrossSlash"),{TEXT("교차 베기"),TEXT("두 무기의 교차 공격으로 적에게 피해를 입힙니다.")}},
            {TEXT("SpellbladeDualWield"),{TEXT("쌍검술"),TEXT("기본 공격을 두 번에 나누어 가합니다. 첫 타는 물리 피해, 두 번째 타는 마법 피해를 입힙니다.")}}
        };
        if (const auto* Found=Data.Find(Id)) return *Found;
        return {TEXT("스킬"),TEXT("이 유닛의 고유 효과입니다.")};
    }
    FString SkillName(const UUnitSkillBase* Skill)
    { return !Skill ? FString() : !Skill->DisplayName.IsEmpty() ? Skill->DisplayName.ToString() : Fallback(Skill->Settings.SkillId).Name; }
    FString ItemText(const FItemDefinition& Item)
    {
        TArray<FString> Lines;
        Lines.Add(Item.Rarity==EItemRarity::Rare?TEXT("희귀 아이템"):TEXT("일반 아이템"));
        // 직접 작성한 설명을 우선하고, 설명이 없을 때만 능력치를 자동 표시한다.
        if (!Item.Description.IsEmpty())
        {
            Lines.Add(Item.Description.ToString());
            return FString::Join(Lines,TEXT("\n"));
        }
        const auto Add=[&](const TCHAR* Label,float Value,bool Percent=false)
        { if (!FMath::IsNearlyZero(Value)) Lines.Add(FString::Printf(TEXT("%s %+g%s"),Label,Percent?Value*100.f:Value,Percent?TEXT("%"):TEXT(""))); };
        const auto& B=Item.Bonuses;
        Add(TEXT("체력"),B.HP); Add(TEXT("공격력"),B.AttackDamage); Add(TEXT("주문력"),B.AbilityPower);
        Add(TEXT("방어력"),B.Armor); Add(TEXT("마법 저항력"),B.MagicResistance); Add(TEXT("공격 속도"),B.AttackSpeed,true);
        Add(TEXT("최대 체력"),B.HealthPercent,true); Add(TEXT("공격력"),B.AttackDamagePercent,true);
        Add(TEXT("주문력"),B.AbilityPowerPercent,true); Add(TEXT("방어력"),B.ArmorPercent,true);
        Add(TEXT("마나 획득"),B.ManaGainPercent,true); Add(TEXT("치명타 확률"),B.CriticalChance,true);
        Add(TEXT("치명타 피해 배율"),B.CriticalMultiplier,true); Add(TEXT("시작 마나"),B.StartMana);
        return FString::Join(Lines,TEXT("\n"));
    }
    FString SkillText(const ABattleUnitBase* Unit,const UUnitSkillBase* Skill)
    {
        if (!Unit || !Skill) return {};
        FString Body=Skill->Description.IsEmpty() ? Fallback(Skill->Settings.SkillId).Detail : Skill->Description.ToString();
        Body=SkillTooltipFormatter::Format(Unit,Skill,Body);
        const bool Active=Skill->IsA<UUnitActiveSkill>();
        TArray<FString> Lines;
        if(Skill->bShowTooltipHeader)Lines.Add(Active ? FString::Printf(TEXT("액티브 · 마나 %.0f"),Unit->FinalStats.MaxMana) : TEXT("패시브"));
        Lines.Add(Body);
        if(!Skill->bAppendAutomaticTooltipStats)return FString::Join(Lines,TEXT("\n"));
        // 전용 스킬은 범용 Effects 배열을 쓰지 않으므로 실제 BP 설정에서 수치를 읽는다.
        const float AD=Unit->FinalStats.AttackDamage, AP=Unit->FinalStats.AbilityPower/100.f;
        const bool Two=Unit->StarLevel==2;
        if(const auto* S=Cast<USpellbladeDualWieldSkill>(Skill))
            Lines.Add(FString::Printf(TEXT("첫 타 물리 피해: %.0f (공격력의 %g%%)\n두 번째 마법 피해: %.0f (주문력의 %g%%)"),
                AD*S->PhysicalAttackDamageRatio,S->PhysicalAttackDamageRatio*100,Unit->FinalStats.AbilityPower*S->MagicalAbilityPowerRatio,S->MagicalAbilityPowerRatio*100));
        if(const auto* S=Cast<UMeleeSplashPassiveSkill>(Skill))
            Lines.Add(FString::Printf(TEXT("양옆 각각 물리 피해: %.0f (공격력의 %g%%)"),AD*S->SplashAttackDamageRatio,S->SplashAttackDamageRatio*100));
        if(const auto* S=Cast<UHeroStrikeSkill>(Skill))
        {
            bool Evolved=false;for(const auto* Other:Unit->GetEquippedSkills())if(const auto* Growth=Cast<UHeroGrowthPassiveSkill>(Other))Evolved=Growth->bEvolved;
            Lines.Add(FString::Printf(TEXT("물리 피해: %.0f\n실제 체력 피해의 %g%% 회복"),AD*(Evolved?S->EvolvedAttackDamageRatio:S->AttackDamageRatio),S->HealthDamageHealRatio*100));
            if(const auto* Area=Cast<UHeroAreaStrikeSkill>(Skill))Lines.Add(FString::Printf(TEXT("추가 마법 피해: %.0f"),Unit->FinalStats.AbilityPower*Area->AbilityPowerRatio));
        }
        if(const auto* S=Cast<UHeroGrowthPassiveSkill>(Skill))Lines.Add(FString::Printf(TEXT("누적 처치 관여: %d / %d\n%s"),S->TotalParticipations,S->RequiredParticipations,S->bEvolved?TEXT("진화 완료"):S->IsA<UHeroFinalGrowthPassiveSkill>()?TEXT("전투 종료 후 최종 진화 선택"):TEXT("전투 종료 후 진화 조건 확인")));
        if(const auto* S=Cast<UBerserkerRageSkill>(Skill))Lines.Add(FString::Printf(TEXT("체력 1%% 손실당 공속 +%g%%\n최대 공속 +%g%%\n평타 체력 피해의 %g%% 회복"),S->AttackSpeedPerMissingHealth,S->MaxAttackSpeedBonus*100,S->BasicAttackLifestealRatio*100));
        if(const auto* S=Cast<URaiderAmbushSkill>(Skill))Lines.Add(FString::Printf(TEXT("물리 피해: %.0f\n사라짐: %g초"),AD*S->AttackDamageRatio,S->VanishSeconds));
        if(const auto* S=Cast<UPriestHealingLightSkill>(Skill))Lines.Add(FString::Printf(TEXT("회복량: %.0f"),(Two?S->TwoStarHealingAt100AP:S->OneStarHealingAt100AP)*AP));
        if(const auto* S=Cast<UPaladinGuardianOathSkill>(Skill))Lines.Add(FString::Printf(TEXT("보호막: %.0f · %g초\n아군 탐색: %d칸"),(Two?S->TwoStarShieldAt100AP:S->OneStarShieldAt100AP)*AP,S->ShieldDuration,S->AllyRange));
        if(const auto* S=Cast<UImperialBlessingSkill>(Skill))
        {
            const float BaseAP=Unit->GetAbilityPowerWithoutPeriodicEffect(TEXT("ImperialBlessing"))/100.f;
            Lines.Add(FString::Printf(TEXT("공격력 +%g%% · 주문력 +%g%%\n초당 회복: %.0f · %d초"),S->AttackDamageBonus*100,S->AbilityPowerBonus*100,(Two?S->TwoStarHealingPerTickAt100AP:S->OneStarHealingPerTickAt100AP)*BaseAP,S->DurationSeconds));
        }
        if(const auto* S=Cast<UBlackfeatherArrowRainSkill>(Skill))Lines.Add(FString::Printf(TEXT("물리 피해: %.0f\n방어력 감소: %g%% · %g초\n발사 후 착탄: %g초"),AD*S->AttackDamageRatio,S->ArmorReduction*100,S->ArmorReductionSeconds,S->ImpactDelaySeconds));
        if(const auto* S=Cast<UThunderMageLightningSkill>(Skill))Lines.Add(FString::Printf(TEXT("마법 피해: %.0f"),(Two?S->TwoStarDamageAt100AP:S->OneStarDamageAt100AP)*AP));
        if(const auto* S=Cast<UShamanWeakeningCurseSkill>(Skill))Lines.Add(FString::Printf(TEXT("1초마다 마법 피해: %.1f · 6회\n마법 저항력 감소: %g%%"),(Two?S->TwoStarDamagePerTickAt100AP:S->OneStarDamagePerTickAt100AP)*AP,S->MagicResistanceReduction*100));
        const bool DamageSkill=Skill->Settings.Effects.ContainsByPredicate([](const auto& E){return E.Kind==EUnitEffectKind::Damage;})
            ||Skill->IsA<UHeroStrikeSkill>()||Skill->IsA<URaiderAmbushSkill>()||Skill->IsA<UBlackfeatherArrowRainSkill>()
            ||Skill->IsA<UThunderMageLightningSkill>()||Skill->IsA<UShamanWeakeningCurseSkill>();
        if(DamageSkill)Lines.Add(TEXT("표시 피해량은 대상의 방어·보호막 적용 전 수치입니다."));
        const auto Values=Unit->GetSkillDisplayValues(Skill);
        for(int32 I=0;I<Skill->Settings.Effects.Num();++I)
        {
            const auto& E=Skill->Settings.Effects[I]; const float V=Values.IsValidIndex(I)?Values[I]:0.f;
            if(E.Kind==EUnitEffectKind::Damage) Lines.Add(FString::Printf(TEXT("%s 피해: %.0f"),E.DamageType==EUnitDamageType::Physical?TEXT("물리"):E.DamageType==EUnitDamageType::Magical?TEXT("마법"):TEXT("고정"),V));
            if(E.Kind==EUnitEffectKind::Healing) Lines.Add(FString::Printf(TEXT("회복량: %.0f"),V));
            if(E.Kind==EUnitEffectKind::Shield) Lines.Add(FString::Printf(TEXT("보호막: %.0f"),V));
            const auto& M=Unit->StarLevel==2&&E.bOverrideModifierAtTwoStars?E.TwoStarModifier:E.Modifier;
            if(E.Kind==EUnitEffectKind::Modifier)
            {
                if(M.bStun)Lines.Add(FString::Printf(TEXT("기절: %g초"),E.Duration));
                if(M.DamageReduction>0)Lines.Add(FString::Printf(TEXT("받는 피해 감소: %g%%"),M.DamageReduction*100));
                if(M.ArmorReduction>0)Lines.Add(FString::Printf(TEXT("방어력 감소: %g%%"),M.ArmorReduction*100));
                if(M.MagicResistanceReduction>0)Lines.Add(FString::Printf(TEXT("마법 저항력 감소: %g%%"),M.MagicResistanceReduction*100));
                if(M.AttackSpeedBonus>0)Lines.Add(FString::Printf(TEXT("공격 속도 증가: %g%%"),M.AttackSpeedBonus*100));
            }
            if(E.Duration>0 && !M.bStun && (E.Kind==EUnitEffectKind::Modifier||E.Kind==EUnitEffectKind::Shield||E.Kind==EUnitEffectKind::EmpowerNextAttack))
                Lines.Add(FString::Printf(TEXT("지속시간: %g초"),E.Duration));
        }
        return FString::Join(Lines,TEXT("\n"));
    }
}
TArray<float> ABattleUnitBase::GetSkillDisplayValues(const UUnitSkillBase* Skill) const
{
    if(!Skill)return {};
    auto Values=CalculateEffectValues(Skill->Settings);Skill->CustomizeEffectValues(Values);return Values;
}
