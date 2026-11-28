# 5코스트 스킬: 원소술사와 비숍

설계 확인일: 2026-11-28. 수치는 노션의 전투 테스트 초안이며 최종 밸런스가 아니다.

- [원소술사 설계](https://app.notion.com/p/4162114e816c812cb1dfc8f6c341d49a)
- [비숍 설계](https://app.notion.com/p/4162114e816c811ea65bd6e5333bbe86)
- 가디언은 이번 작업에서 제외한다.

## 현재 에셋 연결과 적용 순서

읽기 전용 검사: `Saved/Cost5SkillAudit/DT-Before.json`.
검사 당시 DT_Units의 Elementalist는 MageFireball BP, Bishop은 PriestHeal BP를 사용하고 있었다.
BP/DT/모델은 자동으로 덮어쓰지 않았다. 일반 Editor 빌드 후 아래 연결을 적용해야 한다.

| DT 행 | 연결할 스킬 BP | C++ 부모 |
|---|---|---|
| Elementalist | `/Game/BluePrints/Units/Cost5/Elementalist/BP_Skill_ElementalistCast` | ElementalistSkill |
| Bishop | `/Game/BluePrints/Units/Cost5/Bishop/BP_Skill_BishopVictoryBlessing` (새로 생성) | BishopVictoryBlessingSkill |

각 행의 Skill Classes는 기존 임시 스킬을 제거하고 위 BP 한 개로 교체한다.
공통 액티브는 유닛당 한 개만 장착한다. BP_UnitBase/UnitData/외형과 기존 기본공격 설정은 유지한다.

## 원소술사

- 매 전투 얼음창 → 유성 → 얼음창 순서로 반복한다.
- 시전 시작에 다음 주문과 최대 마나를 바꾼다: 얼음창 45, 유성 100.
- 얼음창은 현재 대상 추적 투사체, AP 300% 마법 피해와 공속 -25%/3초.
- 유성은 시전 시작에 최다 적중 후보의 타일을 고정하고 1.5초 뒤 현재 범위 내 적에게 피해를 준다.
  중심은 AP 450%, 거리 1은 그 65%, 거리 2는 40%다.
- 동률은 현재 공격 대상 우선, 이후 시전자와 가까운 적 우선이다.
- 유성 예고/예약은 BeginCast, 일반 모션 종료 처리는 공통 타이밍을 사용한다.
  긴 선딜/캐스팅/후딜 또는 중복 발사 Notify가 착탄을 지연시키거나 다시 예약하지 않는다.
- 예약된 유성은 시전자 사망 뒤에도 같은 전투가 진행 중이면 착탄한다.
  StopCombat/라운드 초기화는 남은 예약을 제거한다.
- OnFormChanged와 OnMeteorTelegraph는 기존 BP 연출 연결 지점으로 유지한다.
  FrostProjectileVisual, 몽타주, 바닥 예고/낙하 VFX·SFX는 에디터 연결이 필요하다.

### 원소술사 DT 입력

| 항목 | 값/처리 |
|---|---|
| Cost | 5 |
| Skill Classes | BP_Skill_ElementalistCast 한 개 |
| Base Stats → Ability Power | 100 |
| Base Stats → Max Mana | 초기값 45 권장. 실제 전투 수치는 스킬이 45/100으로 변경 |
| Base Stats → Start Mana | 노션 미정. 기존 값은 0이며 임시값으로 유지 |
| 나머지 HP/AD/Armor/MR/AS/사거리/이동속도 | 노션 미정. 현재 값을 최종 밸런스로 간주하지 않는다 |
| Basic Attack | 기존 투사체·치명타·적중 마나 유지 |

2성 얼음창/유성 피해 계수도 노션 미정이다. 기존 별도 TwoStar 필드를 보존하며,
기본 3.0/4.5는 1성과 같은 테스트 대체값이다. 2성 최종값으로 확정하지 않는다.

## 비숍: 승리의 축복

Class Defaults의 Bishop 항목:

| 필드 | 1성/2성 공통 기본값 |
|---|---|
| Attack Damage Bonus | 0.3 |
| Ability Power Bonus | 0.3 |
| Attack Speed Bonus | 0.4 |
| Duration Seconds | 5 |
| Cast Seconds | 0.35 |
| Cast Montage | None, 실제 에셋 지정 |
| Use Anim Notify | false |

시전 완료 시 살아 있고 전투 중인 보드 아군을 다시 수집한다. 자신은 포함하고
적/사망자/대기석은 제외한다. 모든 시전자가 `BishopVictoryBlessing` ID를 공유하므로
같은 효과는 중첩하지 않고 5초로 갱신한다. 다른 효과는 기존 공통 능력치 계산을 사용한다.
공속 증가에 마나 차단은 없으며, 대상에 저장된 버프는 시전자 사망 후에도 유지된다.
대상 사망 시 `bRemoveOnDeath` 옵션으로 해당 효과를 제거하고, 전투 종료 시 기존 정리 경로로 제거한다.
기존 효과의 사망 시 정책은 변경하지 않았다.

`OnBlessingApplied(Target, Duration)`는 적용 완료 후 대상별 연출을 넣는 BP 이벤트다.
BP에서 능력치를 다시 더하면 안 된다. 별도 캐스팅/발사 몽타주를 쓰려면 앞서 추가한
Cast Timing/Cast Animation 항목을 사용할 수 있으며 이때 기존 Cast Seconds보다 새 설정이 우선한다.

### 비숍 DT 입력 (노션의 전투 테스트 초안)

| Base Stats 항목 | 1성 입력값 | 2성 결과 |
|---|---|---|
| Max Health | 700 | 1260, 공통 승급 |
| Attack Damage | 35 | 63, 공통 승급 |
| Ability Power | 100 | 100 |
| Armor | 25 | 25 |
| Magic Resistance | 35 | 35 |
| Attack Speed | 0.75 | 0.75 |
| Attack Range | 4 | 4 |
| Movement Speed | 공용 기본값/현재 값 유지 | 동일 |
| Start Mana | 60 | 60 |
| Max Mana | 120 | 120 |
| Critical Chance | 0.25 | 0.25 |
| Critical Multiplier | 1.5 | 1.5 |

Cost=5, Skill Classes=새 비숍 BP 한 개.
Basic Attack은 Projectile/Physical, AttackDamageRatio=1, FlatDamage=0, CanCrit=true.
피해/발사 Notify, 투사체 속도·외형·발사점·모델·몽타주는 현재 정상 연결을 유지하고 PIE에서 확인한다.
기본공격 적중 마나 10은 기존 공통 경로에서 처리한다.

## 검사와 남은 에디터 확인

- `ProjectA.Unit.Elementalist.IceLance`: 얼음창 2성 계수, 비행 뒤 적중과 둔화 만료.
- `ProjectA.Unit.Elementalist.FormManaAndMeteor`: 형태/마나, 타일 선정·거리별 피해,
  시전자 사망, 라운드 초기화, 긴 3단계 캐스팅과 착탄 시계 분리, 중복 예약 방지.
- `ProjectA.Unit.Bishop.VictoryBlessing`: 발동 시점, 대상 필터, 1/2성 버프,
  다른 공속 버프와 합산, 마나 정상 획득, 재적용 갱신, 시전자/대상 사망 및 만료.

검사에서 사용하는 임시 유닛은 DT/실제 BP의 연결을 대신하지 않는다.
실제 BP 생성·DT 교체 후 TestMap에서 두 유닛의 전체 전투와 연출·음량을 확인한다.

2026-11-28 검증: Development Editor/Win64 일반 빌드 성공.
위 신규/수정 스킬과 별도/3단계 시전 관련 5개 검사는 모두 통과했다.
`ProjectA.Unit` 전체 48개 중 46개 통과(경고 포함 1개), 2개는 기존 에셋 기준 검사 실패다.
BehaviorBaseline은 변경된 기사/마법사 수치·타이밍 및 없는 Rogue 행과 불일치하고,
MigratedAssets도 없는 Rogue 행을 요구한다. 해당 BP/DT를 예전 기준으로 되돌리지 않았다.
최종 리포트: `Saved/Automation/Cost5Skills/index.json`.
빌드/실행 로그와 변경 전 DT 검사: `Saved/Cost5SkillAudit/`.
첫 headless 실행의 에셋 탭 복구 충돌은 실행 인자에서 탭 복구를 비활성화하여 우회했다.
이 자동 검사는 NullRHI로 수행했으므로 시각·사운드·실제 맵 PIE 검증과 별개다.
