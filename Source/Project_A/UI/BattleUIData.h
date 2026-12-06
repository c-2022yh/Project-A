#pragma once
#include "CoreMinimal.h"
class ABattleUnitBase;
class UUnitSkillBase;
struct FItemDefinition;
struct FUnitStats;
namespace BattleUIData
{
    FString SkillName(const UUnitSkillBase* Skill);
    FString SkillText(const ABattleUnitBase* Unit,const UUnitSkillBase* Skill);
    FString ItemText(const FItemDefinition& Item);
    FUnitStats BaseStatsForDisplay(const ABattleUnitBase* Unit);
}
