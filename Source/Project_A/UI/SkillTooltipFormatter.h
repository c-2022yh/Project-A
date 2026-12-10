#pragma once
#include "CoreMinimal.h"
class ABattleUnitBase;
class UUnitSkillBase;

// 툴팁 전용 읽기 경로. 스킬/기물의 상태와 설정을 변경하지 않는다.
namespace SkillTooltipFormatter
{
    FString Format(const ABattleUnitBase* Unit,const UUnitSkillBase* Skill,const FString& Template);
}
