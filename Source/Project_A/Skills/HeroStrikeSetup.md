# 견습 용사 액티브: 직접 내려찍기와 흡혈

## 용사 혼합 피해 (2026-12-08)

`UHeroAreaStrikeSkill` / `/Game/BluePrints/Units/Cost1/ApprenticeHero/BP_Skill_HeroAreaStrike`는 기존 AD 물리 피해에 `Ability Power Ratio`만큼의 AP 마법 피해를 추가한다. 기본 AP 계수는 1(100%)이다. 견습 용사의 `UHeroStrikeSkill`에는 AP 피해를 추가하지 않는다.

물리 피해는 방어력, 마법 피해는 마법 저항력으로 각각 계산한다. 한 시전에서 치명타는 한 번만 판정하며 두 피해가 그 결과를 공유한다. 주변 피해에도 각 피해에 `Splash Damage Ratio`를 곱한다. 주 대상의 실제 체력 피해 합계만 회복하고 주변 피해는 회복하지 않는다. 물리 피해로 이미 죽은 적에게 마법 피해를 중복 적용하지 않으며 어느 피해로 처치하든 스킬 막타 관여 2회 규칙을 유지한다. AP 계수와 광역 비율은 시전 시작 시 고정한다.

추가 검사: `ProjectA.Unit.HeroStrike.HybridMitigationAndMagicKill`.

2026-11-28 사용자 변경 결정: 다음 평타 강화 대신 스킬 자체로 내려찍어 피해를 준다.
검 발광은 시전 시작부터 타격까지 유지하고 취소/불발/사망/전투 종료에도 정리한다.

## 클래스와 위치

- C++ 부모: HeroStrikeSkill.
- 기존 BP: `/Game/BluePrints/Units/Cost1/ApprenticeHero/BP_Skill_HeroStrike`.
- BP 클래스 디폴트 → Hero Strike에서 수치와 공격 몽타주를 정한다.
- 기존 BP/DT 에셋을 코드 작업에서 자동 변경하지 않는다. 장착된 Skill Classes는 그대로 사용한다.

| 항목 | 기본값 | 의미 |
|---|---|---|
| Attack Damage Ratio | 2 | 내려찍기 물리 피해 AD 200%. 기본 평타 피해를 더하지 않는다. |
| Evolved Attack Damage Ratio | 3 | 진화 후 AD 300%. |
| Health Damage Heal Ratio | 0.2 | 실제 적 체력 피해의 20% 회복. |
| Evolved Impact Sound | None | 기존 진화 전용 실제 적중음. 공통 Impact.Sound와 중복 지정하지 않는다. |
| Cast Seconds | 0.2초 | 단일 몽타주 모션의 재생 시간. 모션 길이에 맞춰 조정한다. Notify가 없으면 이 시간 뒤 자동 타격. |
| Cast Montage | None | 사용할 내려찍기 공격 몽타주. |
| Use Anim Notify | false | 실제 모션 타격에 맞추려면 true로 설정한다. |

## 모션과 타격 연결

1. 스킬 BP의 **Hero Strike → Cast → Cast Montage**에 내려찍기 몽타주를 넣는다.
2. **Use Anim Notify = true**로 설정한다.
3. 단일 몽타주 방식에서는 **Cast Timing → Use Separate Cast Timing = false**로 둔다.
4. **Cast Seconds**는 재생할 모션 길이로 정한다. 예를 들어 0.8초 모션을 원래 속도로 재생하려면 0.8초로 맞춘다.
5. 몽타주에서 검이 닿는 프레임의 스킬 타격 Notify가 **CommitSkillEffect(ActionId)**를 호출하도록 기존 AnimBP 스킬 Notify 연결을 사용한다. ActionId는 해당 시전의 ID다.
6. 평타에서 복제한 모션이라면 타격 Notify를 그대로 CommitAttackHit로 두지 않는다. Casting 상태에서는 평타 타격 호출이 피해를 만들지 않는다. 종료 Notify는 타격 이후에 두거나 공통 타임아웃으로 종료한다.

기존 선딜/캐스팅/후딜 분리 모드를 선택할 수도 있지만 이 경우 Cast Montage 대신 공통 Casting Montage/Release Montage 설정을 사용한다. 내려찍기 타격 Notify는 Release Montage에 둔다.

## 소리와 검 발광

흐름: **슈웅 + 검 발광 → 내려찍기 모션 → 타격 Notify → 실제 피해/흡혈 + 쾅 → 발광 종료**.

| BP Presentation 슬롯 | 지정할 내용 |
|---|---|
| Applied → Sound | 검에 강한 기운이 모이는 슈웅. 시전 시작 시 1회 |
| State → Glow | 기존 SkillGlowStrength / SkillGlowColor 및 검 Anchor. 시전 시작부터 타격 시도까지 |
| State → Loop | 선택적 검 부착 Niagara. 발광과 같은 수명 |
| Impact → Sound | 실제 적중 시 쾅 1회 |
| Impact → Effect | 실제 적중 대상의 섬광 |
| Healing → Effect | 실제 자기 회복이 있을 때 작은 빛 |
| Release → Sound | 이 구성에서는 비워 둔다. 쾅은 실제 성공한 Impact에서 재생 |

위 두 소리는 몽타주 Play Sound와 공통 슬롯 양쪽에 중복 지정하지 않는다.
발광 파라미터/재질 설정은 [공통 연출 가이드](../Presentation/SkillPresentationSetup.md)를 따른다.

## 판정

- 적이 인접 1칸 안에 있어야 시전한다. 시전자 자신을 대상으로 강화 버프를 장착하지 않는다.
- 피해는 스킬 타격 순간에 바로 적용한다. 다음 평타나 평타 투사체에 강화를 남기지 않는다.
- 시전 시 선택한 대상이 죽거나 인접 범위를 벗어나면 다른 적에게 자동 이전하지 않는다.
- 취소/사망/전투 종료/타격 Notify 누락 시 남은 발광을 정리한다. 실제 피해가 없으면 적중음과 회복은 없다.
- 보호막에 전부 흡수된 타격은 실제 적중이므로 쾅은 재생하지만 회복은 0이다.
- 기존 AD 계수, 진화 계수, 치명타 확률/배율은 유지한다. 공통 피해 증감·방어·보호막은 한 번 적용한다.
- 실제 HealthDamage만 흡혈 기준이며 초과 처치 피해를 포함하지 않는다. 일반 평타에는 해당 흡혈이 없다.
- 직접 스킬이므로 기본 공격 횟수/기본 공격 적중 마나를 추가하지 않는다.
- 중복 CommitSkillEffect/부모 Execute/ApplyImpact 호출은 같은 시전에 피해·흡혈을 반복하지 않는다.
- 성장 패시브와 진화 외형은 기존 구현을 유지한다.

## 검증

`ProjectA.Unit.HeroStrike.*`와 `ProjectA.Unit.Presentation.HeroCastingLifetime`이 직접 타격,
치명타/성급/진화, 실제 피해 흡혈, 타격 전 취소, 중복 Notify, 대상 사망/거리 이탈,
라운드 초기화, 자동 타이머, 시전 발광과 소리 요청 시점을 검사한다.

자동 검사는 실제 화면/소리나 기존 AnimBP Notify 배선의 동작을 증명하지 않는다.
BP에 몽타주·사운드·머티리얼을 지정하고 전투 카메라에서 별도로 확인한다.
