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

## 연출 슬롯 추가 연결 (2026-12-03)

### 원소술사

기존 공통 Presentation 설정은 유지된다. `Elementalist → Presentation → Use Form Presentation`을
켜면 `Frost Presentation`과 `Fire Presentation`을 각각 사용한다. 켠 상태에서 비워둔 항목은 무음/무연출이다.
스킬 수치·얼음/불 순서·마나·유성 예약 시점은 바꾸지 않는다.

| 슬롯 | 얼음창 | 유성 |
|---|---|---|
| Cast Start | 시전 시작 연출/소리 | 시전 시작 연출/소리 |
| Release | 얼음창 발사 성공 순간 | 시전 완료/발동 Notify 순간. 착탄 예약 시점과는 별개 |
| Impact | 적중 대상의 얼음 파편/적중음 | 실제 피해를 받은 적 각각의 적중 연출 |
| Applied | 둔화가 붙는 순간 | 사용하지 않음 |
| State → Loop | 둔화가 유지되는 동안 대상에 부착 | 사용하지 않음 |
| Area Preview | 사용하지 않음 | 시전 시작에 각 범위 타일에 예고. 소리는 전체에서 한 번 |
| Area Impact | 사용하지 않음 | 예약한 시간에 선택한 중앙 타일에서 폭발/착탄음 한 번 |

유성 전체 폭발음은 Area Impact → Sound에 지정하는 것을 권장한다.
해당 소리가 있으면 개별 대상 Impact 소리는 생략해 같은 폭발음이 겹치지 않게 한다.
Area Preview NS는 `User.Duration` Float로 남은 지연 시간을 전달받는다.
예고 NS는 착탄 또는 전투 종료 때 제거된다. State Loop는 대상에 부착되며
기존 입자도 함께 이동시키려면 Niagara의 Local Space도 확인한다.

연출 설정은 PrepareCast에서 시전별로 복사한다. 비행 중인 얼음창이나 예약된 유성이
다음 원소/다음 시전으로 바뀌어도 원래 설정을 사용한다. 시전자 사망 뒤에도 기존 예약 규칙대로
연출하며 StopCombat/라운드 초기화 시 시전별 설정을 비운다.
기존 OnFormChanged / OnMeteorTelegraph BP 이벤트는 유지한다. 기존 BP에서 같은 NS·소리를
직접 생성했다면 새 슬롯과 중복되지 않게 한 경로를 선택한다.

### 비숍

기존 공통 Presentation에 지정한다.

- Cast Start: 시전 시작.
- Release: 유효한 축복 발동 시 시전자에서 한 번.
- Applied: 실제 버프를 받은 아군 각각의 부여 섬광. 기본 설정은 전체 시전에서 소리 한 번.
- State → Loop: 해당 아군의 축복이 유지되는 동안 부착. 만료·대상 사망·전투 종료 시 제거.
- Impact는 축복 부여에 사용하지 않는다.

같은 축복을 갱신해도 지속 NS는 중복 생성하지 않는다. 갱신 시 Applied는 다시 재생한다.
버프와 지속 연출은 시전자가 죽어도 대상의 실제 효과가 끝날 때까지 유지된다.
OnBlessingApplied 이벤트는 기존대로 호출하므로 이미 같은 부여 연출을 넣었다면 중복 생성을 확인한다.

### 현재 에셋 연결 확인과 검증

2026-12-03 읽기 전용 확인: 두 BP 모두 올바른 C++ 부모를 사용한다.
현재 실제 비숍 BP 이름은 예전 안내의 BP_Skill_BishopVictoryBlessing 대신 `BP_BishopBlessing`이다.

| DT 행 | 현재 임시 연결 | 교체할 기존 BP |
|---|---|---|
| Elementalist | BP_Skill_MageFireball | `/Game/BluePrints/Units/Cost5/Elementalist/BP_Skill_ElementalistCast` |
| Bishop | BP_Skill_PriestHeal | `/Game/BluePrints/Units/Cost5/Bishop/BP_BishopBlessing` |

이번 코딩 작업에서 BP/DT는 자동 수정하지 않았다. 위 Skill Classes 교체 후 에셋 연출을 연결한다.
원소술사의 Use Form Presentation 기본값은 false이므로 원소별 슬롯을 사용할 때 켠다.
현재 연결 검사: `Saved/Cost5Presentation/AssetSettings.json`.

Development Editor 빌드 성공. 원소술사 3개·비숍 1개 검사 통과.
전체 ProjectA.Unit 64개 중 62개 통과(경고 포함 1개), 2개는 이전과 같은
BehaviorBaseline / MigratedAssets의 기존 데이터 기준 불일치다.
추가 검사에는 원소별 발사/적중 분리, 다음 시전과 발사자 사망 후 스냅샷 유지,
선택한 타일 중앙 착탄, 광역 소리 중복 억제, 축복 갱신 시 지속 연출 중복 방지와 만료 정리를 포함한다.
리포트: `Saved/Automation/Cost5Presentation/index.json`. 실제 시각·음량은 Play에서 확인한다.

## 유성 통합 NS 연결 (2026-12-05)

원소술사 유성의 Area Impact → Effect는 시전 시작에 선택한 중앙 타일에서 한 번 시작한다.
Area Preview → Effect는 기존대로 범위 타일별 고리만 표시한다.
Area Impact → Sound와 실제 피해는 Meteor Delay 뒤에 적용하고 NS를 다시 생성하지 않는다.
다른 유닛의 Area Impact 생성 시점은 그대로다.

Area Impact NS에 낙하 이미터와 폭발/파편 이미터를 함께 넣는다.
예를 들어 Meteor Delay=1.5이면 낙하 이미터는 1.5초에 중앙에 도달하고,
폭발/파편의 Burst Time은 1.5초로 설정한다. 코드가 내부 Burst Time을 자동 수정하지는 않는다.
`User.Duration` Float도 활성화 전에 전달하므로 필요하면 NS에서 이 값을 참조할 수 있다.
마지막 파편의 수명이 끝날 때까지 NS를 유지하며 전투 종료/라운드 초기화 때 남은 시스템을 제거한다.
시전자의 사망만으로 이미 예약한 유성을 취소하지 않는다.

이제 OnMeteorTelegraph에서 같은 운석 NS를 별도로 Spawn하면 두 번 생성되므로
직접 연결했던 Spawn System 노드는 제거하고 Area Impact 슬롯을 사용한다.
NS 안의 착탄 오디오와 Area Impact Sound를 중복 지정하지 않는다.

### 예고 고리: 중앙 한 개

유성 Area Preview도 중앙에 한 번만 생성하도록 변경했다. 범위 타일마다 작은 원을 표시하지 않는다.
NS_ElementalistMeteorRing의 GroundRing 이미터 Sprite Size를 전체 피해 범위를 덮도록 조절한다.
BP Area Preview Scale을 사용하려면 해당 이미터의 Local Space도 확인한다.
이 변경은 원소술사에만 적용하고 다른 타일 범위 스킬의 기존 예고 생성 방식은 유지한다.
