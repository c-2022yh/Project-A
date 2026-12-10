#include "SkillTooltipFormatter.h"
#include "BattleUIData.h"
#include "../BattleUnitBase.h"
#include "../Skills/UnitSkill.h"
#include "../Skills/HeroGrowthPassiveSkill.h"
#include "../Skills/HeroStrikeSkill.h"
#include "../Skills/ElementalistSkill.h"
#include "../Skills/BasicAttackAPConversionSkill.h"
#include "UObject/UnrealType.h"

namespace
{
    // 객체/함수는 따라가지 않고 스킬 자체와 설정 구조체의 숫자만 읽는다.
    bool ReadNumber(const UUnitSkillBase* Skill,const FString& Path,double& Out)
    {
        TArray<FString> Parts;Path.ParseIntoArray(Parts,TEXT("."),true);
        const UStruct* Type=Skill->GetClass();const void* Container=Skill;
        for(int32 I=0;I<Parts.Num();++I)
        {
            const auto* P=FindFProperty<FProperty>(Type,FName(*Parts[I]));if(!P)return false;
            const void* Value=P->ContainerPtrToValuePtr<void>(Container);
            if(I+1<Parts.Num())
            {
                const auto* Struct=CastField<FStructProperty>(P);if(!Struct)return false;
                Type=Struct->Struct;Container=Value;continue;
            }
            if(const auto* N=CastField<FNumericProperty>(P))
            {Out=N->IsFloatingPoint()?N->GetFloatingPointPropertyValue(Value):double(N->GetSignedIntPropertyValue(Value));return true;}
            if(const auto* B=CastField<FBoolProperty>(P)){Out=B->GetPropertyValue(Value)?1.:0.;return true;}
        }
        return false;
    }
    FString Number(double Value,int32 Precision=-1)
    {
        if(!FMath::IsFinite(Value))return TEXT("-");
        const bool Compact=Precision<0;const int32 Digits=Compact?2:Precision;
        if(FMath::Abs(Value)<.5*FMath::Pow(10.,-Digits))Value=0;
        FString Result=FString::Printf(TEXT("%.*f"),Digits,Value);
        if(Compact&&Result.Contains(TEXT(".")))
        {while(Result.EndsWith(TEXT("0")))Result.LeftChopInline(1);if(Result.EndsWith(TEXT(".")))Result.LeftChopInline(1);}
        return Result;
    }
    using FNumbers=TMap<FString,double>;
    FNumbers Values(const ABattleUnitBase* Unit,const UUnitSkillBase* Skill)
    {
        FNumbers N;
        const auto Add=[&](const TCHAR* Key,double V){N.Add(Key,V);};
        const double AD=Unit->FinalStats.AttackDamage,AP=Unit->FinalStats.AbilityPower;
        const bool Two=Unit->StarLevel==2;
        Add(TEXT("AD"),AD);Add(TEXT("AP"),AP);Add(TEXT("STAR"),Unit->StarLevel);
        Add(TEXT("MANA"),Unit->UsesMana()?Unit->FinalStats.MaxMana:0);
        Add(TEXT("RANGE"),Skill->Settings.CastRange);Add(TEXT("AREA_RADIUS"),Skill->Settings.AreaRadius);
        Add(TEXT("CAST_SECONDS"),Skill->Settings.CastSeconds);
        if(const auto* Active=Cast<UUnitActiveSkill>(Skill))if(Active->bUseSeparateCastTiming)
            Add(TEXT("CAST_SECONDS"),FMath::Max(0.f,Active->WindupSeconds)+(Active->bUseSeparateCastMontages?FMath::Max(0.f,Active->CastingSeconds):0.f));
        const auto Calculated=Unit->GetSkillDisplayValues(Skill);
        double Damage=0,Physical=0,Magic=0,True=0,Healing=0,Shield=0,DamageAD=0,DamageAP=0,DamageBase=0;
        bool HasDamage=false,HasHeal=false,HasShield=false;
        for(int32 I=0;I<Skill->Settings.Effects.Num();++I)
        {
            const auto& E=Skill->Settings.Effects[I];
            double Base=E.BaseValue;
            if(Two)
            {
                if(E.TwoStarBaseValue>=0)Base=E.TwoStarBaseValue;
                else if(E.Kind==EUnitEffectKind::Damage||E.Kind==EUnitEffectKind::Healing||E.Kind==EUnitEffectKind::Shield||E.Kind==EUnitEffectKind::EmpowerNextAttack)Base*=1.8;
            }
            const double V=Calculated.IsValidIndex(I)?Calculated[I]:0;
            const FString Prefix=FString::Printf(TEXT("EFFECT%d."),I);
            const auto Effect=[&](const TCHAR* Key,double Value){N.Add(Prefix+Key,Value);};
            Effect(TEXT("VALUE"),V);Effect(TEXT("BASE"),Base);
            Effect(TEXT("AD_RATIO"),E.AttackDamageRatio*100.);Effect(TEXT("AP_RATIO"),E.AbilityPowerRatio*100.);
            Effect(TEXT("DURATION"),E.Duration);
            const auto& M=Two&&E.bOverrideModifierAtTwoStars?E.TwoStarModifier:E.Modifier;
            Effect(TEXT("ARMOR_REDUCTION"),M.ArmorReduction*100.);Effect(TEXT("MR_REDUCTION"),M.MagicResistanceReduction*100.);
            Effect(TEXT("ATTACK_SPEED_BONUS"),M.AttackSpeedBonus*100.);Effect(TEXT("ATTACK_SPEED_SLOW"),M.AttackSpeedSlow*100.);
            Effect(TEXT("AD_BONUS"),M.AttackDamagePercent*100.);Effect(TEXT("AP_BONUS"),M.AbilityPowerPercent*100.);
            Effect(TEXT("DAMAGE_REDUCTION"),M.DamageReduction*100.);Effect(TEXT("STUN_SECONDS"),M.bStun?E.Duration:0);
            if(E.Kind==EUnitEffectKind::Damage)
            {
                HasDamage=true;Damage+=V;DamageBase+=Base;DamageAD+=E.AttackDamageRatio*100.;DamageAP+=E.AbilityPowerRatio*100.;
                if(E.DamageType==EUnitDamageType::Physical)Physical+=V;else if(E.DamageType==EUnitDamageType::Magical)Magic+=V;else True+=V;
            }
            else if(E.Kind==EUnitEffectKind::Healing||E.Kind==EUnitEffectKind::Shield)
            {
                if(E.Kind==EUnitEffectKind::Healing){HasHeal=true;Healing+=V;}else{HasShield=true;Shield+=V;}
                if(!N.Contains(TEXT("BASE")))
                {Add(TEXT("BASE"),Base);Add(TEXT("AD_RATIO"),E.AttackDamageRatio*100.);Add(TEXT("AP_RATIO"),E.AbilityPowerRatio*100.);}
            }
            if(E.Kind==EUnitEffectKind::Modifier||E.Kind==EUnitEffectKind::Shield||E.Kind==EUnitEffectKind::EmpowerNextAttack)
                if(!N.Contains(TEXT("DURATION")))Add(TEXT("DURATION"),E.Duration);
            if(E.Kind==EUnitEffectKind::Modifier)
            {
                const auto Modifier=[&](const TCHAR* Key,double Value){if(Value!=0&&!N.Contains(Key))Add(Key,Value);};
                Modifier(TEXT("ARMOR_REDUCTION"),M.ArmorReduction*100.);Modifier(TEXT("MR_REDUCTION"),M.MagicResistanceReduction*100.);
                Modifier(TEXT("ATTACK_SPEED_BONUS"),M.AttackSpeedBonus*100.);Modifier(TEXT("ATTACK_SPEED_SLOW"),M.AttackSpeedSlow*100.);
                Modifier(TEXT("AD_BONUS"),M.AttackDamagePercent*100.);Modifier(TEXT("AP_BONUS"),M.AbilityPowerPercent*100.);
                Modifier(TEXT("DAMAGE_REDUCTION"),M.DamageReduction*100.);if(M.bStun)Add(TEXT("STUN_SECONDS"),E.Duration);
            }
        }
        if(HasDamage)
        {
            Add(TEXT("DAMAGE"),Damage);Add(TEXT("PHYSICAL_DAMAGE"),Physical);Add(TEXT("MAGIC_DAMAGE"),Magic);Add(TEXT("TRUE_DAMAGE"),True);
            Add(TEXT("BASE"),DamageBase);Add(TEXT("AD_RATIO"),DamageAD);Add(TEXT("AP_RATIO"),DamageAP);
        }
        if(HasHeal)Add(TEXT("HEAL"),Healing);if(HasShield)Add(TEXT("SHIELD"),Shield);
        const auto Read=[&](const TCHAR* Field,double& V){return ReadNumber(Skill,Field,V);};
        const auto Copy=[&](const TCHAR* Field,const TCHAR* Key,double Scale=1.){double V;if(Read(Field,V))Add(Key,V*Scale);};
        const auto PhysicalHit=[&](double Ratio)
        {Add(TEXT("BASE"),0);Add(TEXT("DAMAGE"),AD*Ratio);Add(TEXT("PHYSICAL_DAMAGE"),AD*Ratio);Add(TEXT("AD_RATIO"),Ratio*100.);Add(TEXT("AP_RATIO"),0);};
        double Ratio=0,Other=0;
        if(Read(TEXT("AttackDamageRatio"),Ratio))
        {
            bool Evolved=false;
            for(const auto* Equipped:Unit->GetEquippedSkills())if(const auto* Growth=Cast<UHeroGrowthPassiveSkill>(Equipped))Evolved|=Growth->bEvolved;
            if(Evolved&&Read(TEXT("EvolvedAttackDamageRatio"),Other))Ratio=Other;
            PhysicalHit(Ratio);
        }
        if (const auto* Area = Cast<UHeroAreaStrikeSkill>(Skill))
        {
            const double MainRatio = Ratio;
            const double MagicDamage = AP * FMath::Max(0.f, Area->AbilityPowerRatio);
            Add(TEXT("MAGIC_DAMAGE"), MagicDamage);
            Add(TEXT("AP_RATIO"), FMath::Max(0.f, Area->AbilityPowerRatio) * 100.f);
            Add(TEXT("DAMAGE"), AD * MainRatio + MagicDamage);
            Add(TEXT("SECONDARY_DAMAGE"), (AD * MainRatio + MagicDamage) * FMath::Clamp(Area->SplashDamageRatio, 0.f, 1.f));
            Add(TEXT("SPLASH_PERCENT"), FMath::Clamp(Area->SplashDamageRatio, 0.f, 1.f) * 100.f);
            Add(TEXT("SPLASH_RADIUS"), Area->SplashRadius);
        }
        if(Read(TEXT("SplashAttackDamageRatio"),Ratio))PhysicalHit(Ratio);
        if(Read(TEXT("PrimaryAttackDamageRatio"),Ratio))
        {
            PhysicalHit(Ratio);
            if(Read(TEXT("SecondaryAttackDamageRatio"),Other)){Add(TEXT("SECONDARY_DAMAGE"),AD*Other);Add(TEXT("SECONDARY_AD_RATIO"),Other*100.);}
        }
        if(Read(TEXT("PhysicalAttackDamageRatio"),Ratio)&&Read(TEXT("MagicalAbilityPowerRatio"),Other))
        {
            Add(TEXT("BASE"),0);Add(TEXT("DAMAGE"),AD*Ratio+AP*Other);Add(TEXT("PHYSICAL_DAMAGE"),AD*Ratio);Add(TEXT("MAGIC_DAMAGE"),AP*Other);
            Add(TEXT("AD_RATIO"),Ratio*100.);Add(TEXT("AP_RATIO"),Other*100.);
        }
        if(Read(Two?TEXT("TwoStarDamageAt100AP"):TEXT("OneStarDamageAt100AP"),Ratio))
        {Add(TEXT("DAMAGE"),AP*Ratio/100.);Add(TEXT("MAGIC_DAMAGE"),AP*Ratio/100.);Add(TEXT("BASE"),0);Add(TEXT("AD_RATIO"),0);Add(TEXT("AP_RATIO"),Ratio);}
        if(Read(Two?TEXT("TwoStarDamagePerTickAt100AP"):TEXT("OneStarDamagePerTickAt100AP"),Ratio))
        {
            Add(TEXT("DAMAGE"),AP*Ratio/100.);Add(TEXT("MAGIC_DAMAGE"),AP*Ratio/100.);Add(TEXT("AP_RATIO"),Ratio);Add(TEXT("AD_RATIO"),0);Add(TEXT("BASE"),0);
            Add(TEXT("TICK_DAMAGE"),AP*Ratio/100.);Add(TEXT("TICKS"),6);Add(TEXT("TOTAL_DAMAGE"),AP*Ratio/100.*6);Add(TEXT("DURATION"),6);
        }
        if(Read(Two?TEXT("TwoStarHealingAt100AP"):TEXT("OneStarHealingAt100AP"),Ratio))
        {Add(TEXT("HEAL"),AP*Ratio/100.);Add(TEXT("AP_RATIO"),Ratio);Add(TEXT("AD_RATIO"),0);Add(TEXT("BASE"),0);}
        if(Read(Two?TEXT("TwoStarShieldAt100AP"):TEXT("OneStarShieldAt100AP"),Ratio))
        {
            Add(TEXT("SHIELD"),AP*Ratio/100.);Add(TEXT("SHIELD_AP_RATIO"),Ratio);
            // 피해와 보호막을 함께 쓰는 스킬의 피해 계수를 덮어쓰지 않는다.
            if(!N.Contains(TEXT("DAMAGE"))){Add(TEXT("AP_RATIO"),Ratio);Add(TEXT("AD_RATIO"),0);Add(TEXT("BASE"),0);}
        }
        if(Read(Two?TEXT("TwoStarHealingPerTickAt100AP"):TEXT("OneStarHealingPerTickAt100AP"),Ratio))
        {
            const double HealingAP=Skill->Settings.SkillId==TEXT("ImperialBlessing")?Unit->GetAbilityPowerWithoutPeriodicEffect(TEXT("ImperialBlessing")):AP;
            Add(TEXT("HEAL"),HealingAP*Ratio/100.);Add(TEXT("HEAL_AP_RATIO"),Ratio);
        }
        Copy(TEXT("DurationSeconds"),TEXT("DURATION"));Copy(TEXT("ShieldDuration"),TEXT("DURATION"));
        Copy(TEXT("StunSeconds"),TEXT("STUN_SECONDS"));
        if(!N.Contains(TEXT("DURATION")))Copy(TEXT("StunSeconds"),TEXT("DURATION"));
        Copy(TEXT("ArmorReduction"),TEXT("ARMOR_REDUCTION"),100.);Copy(TEXT("MagicResistanceReduction"),TEXT("MR_REDUCTION"),100.);
        Copy(TEXT("AttackDamageBonus"),TEXT("AD_BONUS"),100.);Copy(TEXT("AbilityPowerBonus"),TEXT("AP_BONUS"),100.);
        Copy(TEXT("AttackSpeedBonus"),TEXT("ATTACK_SPEED_BONUS"),100.);Copy(TEXT("BasicAttackLifestealRatio"),TEXT("LIFESTEAL"),100.);
        Copy(TEXT("HealthDamageHealRatio"),TEXT("LIFESTEAL"),100.);Copy(TEXT("VanishSeconds"),TEXT("VANISH_SECONDS"));
        if(const auto* S=Cast<UElementalistSkill>(Skill))
        {
            const double FrostRatio=Two?S->FrostTwoStarAPRatio:S->FrostOneStarAPRatio,FireRatio=Two?S->FireTwoStarAPRatio:S->FireOneStarAPRatio;
            Add(TEXT("FROST_DAMAGE"),AP*FrostRatio);Add(TEXT("FIRE_DAMAGE"),AP*FireRatio);
            Add(TEXT("FROST_AP_RATIO"),FrostRatio*100.);Add(TEXT("FIRE_AP_RATIO"),FireRatio*100.);
            const double Current=S->GetForm()==EElementalForm::Fire?FireRatio:FrostRatio;
            Add(TEXT("DAMAGE"),AP*Current);Add(TEXT("MAGIC_DAMAGE"),AP*Current);Add(TEXT("AP_RATIO"),Current*100.);Add(TEXT("AD_RATIO"),0);Add(TEXT("BASE"),0);
        }
        const auto APOnly=[&](EUnitEffectKind Kind,double Ratio)
        {
            int32 Count=0;
            for(int32 I=0;I<Skill->Settings.Effects.Num();++I)if(Skill->Settings.Effects[I].Kind==Kind)
            {
                ++Count;N.Add(FString::Printf(TEXT("EFFECT%d.AP_RATIO"),I),Ratio*100.);
                N.Add(FString::Printf(TEXT("EFFECT%d.AD_RATIO"),I),0);N.Add(FString::Printf(TEXT("EFFECT%d.BASE"),I),0);
            }
            if(Count){Add(TEXT("BASE"),0);Add(TEXT("AD_RATIO"),0);Add(TEXT("AP_RATIO"),Ratio*100.*Count);}
        };
        if(const auto* Knight=Cast<UKnightShieldSkill>(Skill))APOnly(EUnitEffectKind::Shield,Knight->GetShieldAPRatio());
        if(const auto* Mage=Cast<UMageFireballSkill>(Skill))APOnly(EUnitEffectKind::Damage,Mage->GetDamageAPRatio());
        if(const auto* OnHit=Cast<UBasicAttackAPConversionSkill>(Skill))
        {
            Add(TEXT("AP_RATIO"),OnHit->GetBasicAttackAPRatio()*100.);
            Add(TEXT("EFFECT0.AP_RATIO"),OnHit->GetBasicAttackAPRatio()*100.);
        }
        return N;
    }
}

FString SkillTooltipFormatter::Format(const ABattleUnitBase* Unit,const UUnitSkillBase* Skill,const FString& Template)
{
    if(!Unit||!Skill)return Template;
    const auto N=Values(Unit,Skill);FString Out;
    for(int32 I=0;I<Template.Len();)
    {
        if(I+1<Template.Len()&&Template[I]==TEXT('{')&&Template[I+1]==TEXT('{')){Out+=TEXT('{');I+=2;continue;}
        if(I+1<Template.Len()&&Template[I]==TEXT('}')&&Template[I+1]==TEXT('}')){Out+=TEXT('}');I+=2;continue;}
        if(Template[I]!=TEXT('{')){Out+=Template[I++];continue;}
        const int32 End=Template.Find(TEXT("}"),ESearchCase::CaseSensitive,ESearchDir::FromStart,I+1);
        if(End==INDEX_NONE){Out+=Template.Mid(I);break;}
        const FString Token=Template.Mid(I+1,End-I-1);FString Key,Specifier;
        if(!Token.Split(TEXT(":"),&Key,&Specifier))Key=Token;
        Key.TrimStartAndEndInline();Specifier=Specifier.ToLower();
        FString Replacement;bool Found=false;
        if(Specifier.IsEmpty()&&(Key.Equals(TEXT("NAME"),ESearchCase::IgnoreCase)||Key.Equals(TEXT("TYPE"),ESearchCase::IgnoreCase)))
        {Replacement=Key.Equals(TEXT("NAME"),ESearchCase::IgnoreCase)?BattleUIData::SkillName(Skill):Skill->IsA<UUnitActiveSkill>()?TEXT("액티브"):TEXT("패시브");Found=true;}
        double V=0;const auto* Known=N.Find(Key.ToUpper());
        if(Known)V=*Known;
        if(Known||ReadNumber(Skill,Key,V))
        {
            if(Specifier.IsEmpty()){Replacement=Number(V);Found=true;}
            else if(Specifier==TEXT("percent")){Replacement=Number(V*100.)+TEXT("%");Found=true;}
            else if(Specifier.Len()==1&&Specifier[0]>=TEXT('0')&&Specifier[0]<=TEXT('3'))
            {Replacement=Number(V,Specifier[0]-TEXT('0'));Found=true;}
        }
        Out+=Found?Replacement:Template.Mid(I,End-I+1);I=End+1;
    }
    return Out;
}
