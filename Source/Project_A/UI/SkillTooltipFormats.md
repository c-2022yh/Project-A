# 스킬 툴팁 문구와 자동 값 포맷

## 값에 색 넣기

`DA_BattleHUDStyle → Style → Tooltip Colors`에서 색을 수정한다. 태그는 숫자 치환 후 적용하며, 태그가 없는 문장은 흰색이다. 스킬·장착 아이템 설명 카드와 일반 호버 툴팁 본문에서 사용할 수 있다. 기존 BP 문구는 자동으로 수정하지 않는다.

| 태그 | DA 항목 | 기본 색 |
|---|---|---|
| `<physical>...</>` | Tooltip Physical Color | 주황: 물리 피해·공격력 계수 |
| `<magic>...</>` | Tooltip Magic Color | 하늘색: 마법 피해·주문력 계수 |
| `<heal>...</>` | Tooltip Heal Color | 초록: 회복량 |
| `<shield>...</>` | Tooltip Shield Color | 금색: 보호막량 |
| `<highlight>...</>` | Tooltip Highlight Color | 노랑: 지속시간·기절·버프·디버프 수치 |

```text
대상에게 <physical>{PHYSICAL_DAMAGE:0}</>의 물리 피해를 입힙니다.
공격력 계수: <physical>{AD_RATIO}%</>
마법 피해: <magic>{MAGIC_DAMAGE:0}</> (주문력 <magic>{AP_RATIO}%</>)
체력을 <heal>{HEAL:0}</> 회복합니다.
<shield>{SHIELD:0}</>의 보호막을 <highlight>{DURATION}초</> 동안 부여합니다.
<highlight>{STUN_SECONDS}초</> 동안 기절시킵니다.
```

위 예시는 각 효과가 있는 스킬에서 필요한 줄만 사용한다. 색은 자동 추론하지 않으므로 `{DAMAGE}`도 물리 스킬이면 `<physical>{DAMAGE:0}</>`, 마법 스킬이면 `<magic>{DAMAGE:0}</>`로 감싼다. `%`나 `초`까지 같은 색으로 표시하려면 닫는 `</>`를 단위 뒤에 둔다. 태그 이름은 대소문자를 구분하지 않으며 알 수 없거나 닫히지 않은 태그는 원문으로 남는다. 태그는 본문용이며 스킬 이름에는 적용하지 않는다. 색 변경은 저장 후 Play를 다시 시작하면 적용된다.

각 스킬 BP를 열고 **클래스 디폴트 → UI → Description**에 작성한다. 줄바꿈도 그대로 표시한다. 이름과 아이콘은 기존 Display Name / Icon을 사용한다.

직접 문구를 구성할 때 **UI → Tooltip → Append Automatic Tooltip Stats**를 끈다. 켜면 기존 자동 피해량·버프·지속시간 설명이 문구 뒤에 추가된다. **Show Tooltip Header**를 끄면 자동으로 붙는 `액티브 · 마나 60` / `패시브` 줄도 없어진다. 두 옵션은 기존 BP를 보존하기 위해 기본으로 켜져 있다. 기존 BP의 Description과 체크값은 자동 변경하지 않았다.

포맷은 실제 유닛의 현재 능력치·성급과 스킬 설정에서 읽는다. 설명에 숫자를 쓰는 것으로 실제 스킬 계수가 바뀌지는 않는다. 피해/회복/보호막 수치는 방어·피해 감소·보호막 소모·치명타·과잉 회복 제한 적용 전의 예상값이다. 타겟별 최종 피해나 흡혈 회복량은 미리 확정할 수 없다.

## 가장 자주 쓰는 포맷

| 포맷 | 의미 |
|---|---|
| `{NAME}` / `{TYPE}` | 스킬 이름 / 액티브·패시브 |
| `{AD}` / `{AP}` | 현재 공격력 / 주문력. 장비·버프를 반영 |
| `{STAR}` | 현재 성급 |
| `{MANA}` | 유닛의 최대 마나. 패시브만 있는 유닛은 0 |
| `{RANGE}` / `{AREA_RADIUS}` | Settings의 시전 사거리 / 범위 반경. 전용 스킬의 고정 범위와는 다를 수 있음 |
| `{CAST_SECONDS}` | 효과 발동까지의 시전 시간. 별도 모션 모드는 선딜 + 캐스팅 시간 |
| `{DAMAGE}` | 대표 피해량. 쌍검술·교차 베기는 물리+마법 합계, 방향성 공격은 주 대상 피해 |
| `{PHYSICAL_DAMAGE}` / `{MAGIC_DAMAGE}` / `{TRUE_DAMAGE}` | 해당 종류 피해. 이 값을 사용하는 스킬에서 제공 |
| `{BASE}` | 성급을 반영한 기본 수치. 공격력/AP 계수로 계산한 부분은 제외 |
| `{AD_RATIO}` / `{AP_RATIO}` | 대표 피해/회복/보호막의 AD/AP 계수, **퍼센트 숫자**. 1.8배는 180 |
| `{HEAL}` / `{SHIELD}` | 현재 성급·AP를 반영한 회복량 / 보호막량 |
| `{DURATION}` | 유지 시간. 버프·보호막·기절 등에 사용. 일회성 피해에는 없음 |
| `{STUN_SECONDS}` | 기절 시간 |
| `{ARMOR_REDUCTION}` / `{MR_REDUCTION}` | 방어력 / 마법 저항력 감소율, 퍼센트 숫자 |
| `{ATTACK_SPEED_BONUS}` / `{ATTACK_SPEED_SLOW}` | 공속 증가 / 감소율, 퍼센트 숫자 |
| `{AD_BONUS}` / `{AP_BONUS}` / `{DAMAGE_REDUCTION}` | 공격력 증가 / 주문력 증가 / 받는 피해 감소율, 퍼센트 숫자 |
| `{LIFESTEAL}` | 광전사 평타 흡혈 또는 용사 스킬의 실제 체력 피해 회복 비율, 퍼센트 숫자 |
| `{VANISH_SECONDS}` | 급습·그림자 습격의 사라짐 시간 |
| `{SECONDARY_DAMAGE}` / `{SECONDARY_AD_RATIO}` | 바바리안·창술사·흑기사의 추가 칸 피해 / AD 계수 |
| `{TICK_DAMAGE}` / `{TICKS}` / `{TOTAL_DAMAGE}` | 주술사 저주의 1회 피해 / 6회 / 전부 적중했을 때 합계 |
| `{HEAL_AP_RATIO}` | 제국 사제의 초당 회복 AP 계수. 회복량은 자기 버프의 중복 증폭을 제외한 계산 |
| `{FROST_DAMAGE}` / `{FIRE_DAMAGE}` | 원소술사의 얼음창 / 운석 피해. 두 형태를 한 설명에 표시 가능 |
| `{FROST_AP_RATIO}` / `{FIRE_AP_RATIO}` | 원소술사 각 형태의 AP 계수, 퍼센트 숫자 |

피해·버프 등 전용 포맷은 **그 효과가 실제로 있는 스킬**에서 사용한다. 해당 스킬에 없는 포맷은 중괄호를 포함해 그대로 남겨 오타나 잘못된 포맷을 확인할 수 있게 한다. 일반 다중 피해 효과는 합산하고, 주 대상/보조 칸이 다른 방향성 스킬은 위의 전용 포맷으로 구분한다.

`AD_RATIO`, `AP_RATIO`, 감소율·증가율·흡혈 별칭에는 이미 100을 곱한 값이 들어 있다. **`{AD_RATIO}%`**처럼 쓰며 `:percent`를 또 붙이지 않는다.

## 숫자 표시 방법

| 작성 | 표시 예 |
|---|---|
| `{DAMAGE}` | 최대 소수 둘째 자리, 끝의 0 생략. 예: 150, 32.4 |
| `{DAMAGE:0}` | 정수로 반올림. 예: 150 |
| `{DAMAGE:1}` / `{DAMAGE:2}` / `{DAMAGE:3}` | 소수 자릿수 고정. 예: 150.0 / 150.00 / 150.000 |
| `{AttackDamageRatio}` | 원본 계수. 예: 1.8 |
| `{AttackDamageRatio:percent}` | 원본 값 ×100에 `%`까지 붙임. 예: 180% |
| `{{DAMAGE}}` | 치환하지 않고 문자 `{DAMAGE}` 자체 표시 |

포맷 이름은 대소문자를 구분하지 않는다. 지원하지 않는 이름·표시 방식·닫히지 않은 중괄호는 원문을 유지한다. 수식을 실행하는 기능은 없으므로 `{AD*2}` 대신 실제 계수와 `{DAMAGE}`를 사용한다.

## 실제 BP 설정 필드 직접 읽기

중괄호 안에 **C++/BP 변수의 실제 이름**을 적으면 해당 스킬의 숫자를 읽는다. `Attack Damage Ratio`라는 항목은 보통 `{AttackDamageRatio}`로 읽는다. 프로젝트 기본 스킬의 주요 변수는 아래 표에 정리했다. BP에서 추가한 숫자 변수도 읽을 수 있다. 단, 해당 변수를 실제 스킬 계산에 사용해야 수치가 서로 맞는다.

숫자·정수·bool(0/1)을 읽을 수 있다. `{Settings.CastSeconds}`처럼 설정 구조체 안으로 들어갈 수도 있다. 오브젝트 참조·함수·배열은 따라가지 않으며, 효과 배열은 다음 절의 EFFECT 포맷을 사용한다.

| 유닛/스킬 | 직접 읽을 수 있는 주요 변수와 예시 |
|---|---|
| 기사 | `{OneStarShieldAPRatio:percent}`, `{TwoStarShieldAPRatio:percent}`. `{SHIELD}`와 `{AP_RATIO}`는 현재 성급·AP 기준. 고정 보호막값은 더하지 않음 |
| 마법사 | `{OneStarDamageAPRatio:percent}`, `{TwoStarDamageAPRatio:percent}`. `{DAMAGE}`와 `{AP_RATIO}`는 현재 성급·AP 기준. 고정 피해는 더하지 않음 |
| 궁수 / 무도가 | 아래의 EFFECT0 포맷 사용. Settings → Effects의 수치를 읽음 |
| 견습 용사 내려찍기 | `{AttackDamageRatio:percent}`, `{EvolvedAttackDamageRatio:percent}`, `{HealthDamageHealRatio:percent}`. `{AD_RATIO}`와 `{DAMAGE}`는 현재 진화 여부를 반영 |
| 용사의 성장 | `{TotalParticipations}`, `{RequiredParticipations}`, `{bEvolved}` |
| 도적 / 그림자 무희 | `{AttackDamageRatio:percent}`, `{VanishSeconds}`, `{ArrivalAttackSeconds}` |
| 바바리안 광전사 | `{AttackSpeedPerMissingHealth}%`, `{MaxAttackSpeedBonus:percent}`, `{BasicAttackLifestealRatio:percent}`. 첫 값 0.8은 이미 '체력 1% 손실당 공속 0.8%' 의미이므로 :percent를 붙이지 않음 |
| 주술사 | `{OneStarDamagePerTickAt100AP}`, `{TwoStarDamagePerTickAt100AP}`, `{MagicResistanceReduction:percent}` |
| 사제 | `{OneStarHealingAt100AP}`, `{TwoStarHealingAt100AP}` |
| 팔라딘 | `{OneStarShieldAt100AP}`, `{TwoStarShieldAt100AP}`, `{ShieldDuration}`, `{AllyRange}` |
| 제국 사제 | `{AttackDamageBonus:percent}`, `{AbilityPowerBonus:percent}`, `{DurationSeconds}`, `{OneStarHealingPerTickAt100AP}`, `{TwoStarHealingPerTickAt100AP}` |
| 검은깃 사수 | `{AttackDamageRatio:percent}`, `{ArmorReduction:percent}`, `{ArmorReductionSeconds}`, `{ImpactDelaySeconds}` |
| 뇌전술사 | `{OneStarDamageAt100AP}`, `{TwoStarDamageAt100AP}`, `{StunSeconds}` |
| 창술사 / 흑기사 / 대지 강타 | `{PrimaryAttackDamageRatio:percent}`, `{SecondaryAttackDamageRatio:percent}`. 흑기사는 `{StunSeconds}`도 제공 |
| 저격수 | `{ShotInterval}`, `{AttackDamageRatio:percent}` |
| 룬 검사 두 스킬 | `{PhysicalAttackDamageRatio:percent}`, `{MagicalAbilityPowerRatio:percent}` |
| 비숍 | `{AttackDamageBonus:percent}`, `{AbilityPowerBonus:percent}`, `{AttackSpeedBonus:percent}`, `{DurationSeconds}` |
| 원소술사 | `{FrostOneStarAPRatio:percent}`, `{FrostTwoStarAPRatio:percent}`, `{FrostAttackSpeedSlow:percent}`, `{FrostSlowSeconds}`, `{FireOneStarAPRatio:percent}`, `{FireTwoStarAPRatio:percent}`, `{MeteorDelay}` |
| 적 근접 스플래시 | `{SplashAttackDamageRatio:percent}` |
| AP 평타 전환 | `{OneStarAPRatio:percent}`, `{TwoStarAPRatio:percent}`. `{DAMAGE}`와 `{AP_RATIO}`는 현재 성급·AP를 반영한 마법 평타 피해와 계수 |
| 공통 시전 설정 | `{WindupSeconds}`, `{CastingSeconds}`, `{RecoverySeconds}`. 실제 사용 여부는 별도 타이밍/몽타주 옵션에 따름 |

`At100AP` 변수는 **AP 100일 때의 수치**다. 예를 들어 300이면 AP 1당 3, 즉 300% AP다. 원본 필드에 :percent를 붙이면 30000%가 되므로, 보통 `{AP_RATIO}%`를 사용한다.

## Settings → Effects 배열용 포맷

**배열 인덱스는 0부터 시작한다.** 아래의 0을 1, 2 등으로 바꾸면 다음 효과를 읽는다. 첫 효과가 방깎이고 두 번째가 피해라면 피해는 EFFECT1이다. 실제 배열 순서를 확인한다.

| 포맷 | 의미 |
|---|---|
| `{EFFECT0.VALUE}` | 성급·현재 AD/AP·전용 보정을 반영한 효과값 |
| `{EFFECT0.BASE}` | 성급을 반영한 기본 수치 |
| `{EFFECT0.AD_RATIO}` / `{EFFECT0.AP_RATIO}` | 이 효과의 계수, 퍼센트 숫자 |
| `{EFFECT0.DURATION}` | 원본 Duration. 버프·보호막 등 실제 시간 효과에서만 사용 |
| `{EFFECT0.ARMOR_REDUCTION}` / `{EFFECT0.MR_REDUCTION}` | 성급별 Modifier를 반영한 감소율 |
| `{EFFECT0.ATTACK_SPEED_BONUS}` / `{EFFECT0.ATTACK_SPEED_SLOW}` | 공속 증가/감소율 |
| `{EFFECT0.AD_BONUS}` / `{EFFECT0.AP_BONUS}` | 공격력/주문력 증가율 |
| `{EFFECT0.DAMAGE_REDUCTION}` / `{EFFECT0.STUN_SECONDS}` | 받는 피해 감소율 / 기절 시간 |

효과의 Two Star Base Value가 음수이면 전투 코드와 동일하게 기본 피해/회복/보호막/평타 강화 수치에만 1.8배를 적용한다. AD/AP 계수는 그대로이며 Two Star Modifier가 켜져 있으면 2성 버프율을 읽는다.

전용 처리 스킬은 Effects가 비어 있거나 발사 스냅샷을 보관하는 경우가 있으므로, 공통/전용 별칭이나 실제 필드 포맷을 우선 사용한다. 원소술사의 `{DAMAGE}`는 다음 사용할 형태를 기준으로 하며, `{FROST_DAMAGE}`와 `{FIRE_DAMAGE}`로 두 형태를 모두 표시할 수도 있다.

## 복사해서 쓰는 예시

기사:
```text
자신에게 {SHIELD:0}의 보호막을 {DURATION}초 동안 부여합니다.
```

마법사:
```text
화염구를 발사해 대상과 주변 적에게 {DAMAGE:0}의 마법 피해를 입힙니다.
기본 피해 {BASE:0} + 공격력 {AD_RATIO}% + 주문력 {AP_RATIO}%
```

궁수 속사:
```text
{DURATION}초 동안 공격 속도가 {ATTACK_SPEED_BONUS}% 증가합니다.
```

견습 용사:
```text
검을 내려쳐 {DAMAGE:0}의 물리 피해를 입힙니다. (공격력 {AD_RATIO}%)
실제 체력 피해의 {LIFESTEAL}%를 회복합니다.
```

주술사:
```text
마법 저항력을 {MR_REDUCTION}% 감소시킵니다.
1초마다 {TICK_DAMAGE:1}의 마법 피해를 {TICKS}회 입힙니다.
총 피해량: {TOTAL_DAMAGE:1}
```

사제:
```text
체력이 낮은 아군의 체력을 {HEAL:0} 회복합니다. (주문력 {AP_RATIO}%)
```

검은깃 사수:
```text
적이 있는 타일 중 가장 많은 적을 맞힐 수 있는 곳에 화살비를 발사합니다.
방어력 {ARMOR_REDUCTION}% 감소 · {ArmorReductionSeconds}초
물리 피해: {DAMAGE:0} (공격력 {AD_RATIO}%)
```

룬 검사 교차 베기 / 쌍검술:
```text
물리 피해 {PHYSICAL_DAMAGE:0} (공격력 {AD_RATIO}%)
마법 피해 {MAGIC_DAMAGE:0} (주문력 {AP_RATIO}%)
합계: {DAMAGE:0}
```

원소술사:
Display Name 예시: `원소의 순환`. 두 주문을 한 설명 카드에 함께 표시한다. `Show Tooltip Header`와 `Append Automatic Tooltip Stats`를 끄고, 본문에 각 주문의 마나를 직접 표시한다. 실제 최대 마나는 다음 사용할 주문에 따라 바뀌는 기존 규칙을 유지한다.
```text
얼음창과 유성을 번갈아 사용합니다.

얼음창 · 마나 {FrostMaxMana:0}
대상에게 얼음창을 던져 <magic>{FROST_DAMAGE:0} (주문력의 {FROST_AP_RATIO}%)</>의 마법 피해를 입히고, <highlight>{FrostSlowSeconds}초</> 동안 공격 속도를 <highlight>{FrostAttackSpeedSlow:percent}</> 감소시킵니다.

유성 · 마나 {FireMaxMana:0}
가장 많은 적을 맞힐 수 있는 위치에 유성을 떨어뜨려 중앙의 적에게 <magic>{FIRE_DAMAGE:0} (주문력의 {FIRE_AP_RATIO}%)</>의 마법 피해를 입힙니다.
중앙에서 1칸 거리의 적은 중앙 피해의 <magic>{MeteorInnerScale:percent}</>, 2칸 거리의 적은 <magic>{MeteorOuterScale:percent}</>를 받습니다.
```

적 근접 스플래시:
```text
기본 공격 시 대상 양옆 두 칸에 각각 {DAMAGE:0}의 물리 피해를 입힙니다.
추가 피해 계수: 공격력의 {AD_RATIO}%
```
