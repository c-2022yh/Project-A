# 룬 검사 평타·교차 베기 연출

## 평타

- DT_Units 룬 검사 행의 Basic Attack → Use Anim Notify를 켠다.
- 평타 몽타주 `AM_Spellblade_Attack`의 두 베기 프레임에 기존 `AttackHit` Notify를 각각 넣는다.
- 공통 ABP의 기존 AttackHit → Commit Attack Hit 연결을 사용한다. 새 ABP 이벤트는 필요 없다.
- 첫 호출은 물리 AD 50%, 둘째 호출은 마법 AP 35%다. 세 번째부터는 무시한다.
- Notify 모드에서는 Followup Time Ratio로 둘째 타가 자동 발동하지 않는다.
- 평타 Use Anim Notify를 끈 타이머 방식은 기존 Followup Time Ratio를 사용한다.
  이 경우 Dual Wield → Use Followup Anim Notify도 꺼야 둘째 타가 타이머로 동작한다.
- 이전에 SpellbladeFirstHit / SpellbladeSecondHit를 만들었다면 두 Notify를 AttackHit으로 교체한다.
  기존 별도 후속 함수 호출 경로도 작동하지만 같은 프레임에 두 경로를 함께 넣지 않는다.
- 공격 종료 Notify는 둘째 타 뒤에 둔다. 마나와 기본 적중 카운트는 콤보당 한 번이고, 치명타 결과는 두 타가 공유한다.
- 첫 타에 적이 죽으면 둘째 타는 헛스윙한다. CurrentTarget이 바뀌어도 타격 대상은 최초 대상으로 고정한다.

## 교차 베기

`/Game/BluePrints/Units/Cost4/Spellblade/BP_Skill_SpellbladeCrossSlash` 클래스 기본값:

| 항목 | 설정 |
|---|---|
| Cross Slash → Cast Montage | AM_Spellblade_Skill |
| Cross Slash → Use Anim Notify | 켬. 기존 스킬 타격 Notify를 교차 프레임에 한 개 배치 |
| Cross Slash → Cast Seconds | 단일 몽타주 방식에서는 원하는 전체 동작 시간 |
| Presentation → Cast Start → Sound | 시전 시작 마력 응축음 |
| Presentation → Impact → Effect | 추후 제작할 X자 검흔 NS |
| Presentation → Impact → Sound | 타격음 |
| Presentation → State → Glow → Strength Parameter | 두 검 머티리얼에 존재하는 추가 발광 스칼라 이름. 기본 SkillGlowStrength |
| Presentation → State → Glow → Strength | 시전 중 발광 강도. 0이면 꺼짐 |
| Presentation → State → Glow → Color Parameter | None이면 각 검의 기존 색 유지 |

교차 베기는 State → Glow 설정을 MainHand와 OffHand에 같이 적용한다. Glow의 Anchor 값과 무관하다.
색을 각각 머티리얼에서 정했다면 Color Parameter를 None으로 둔다.
Cast Timing의 별도 시간/몽타주 방식을 켰다면 해당 설정이 단일 Cast Montage/Seconds보다 우선한다.

## 기본 발광 보존

스킬 시작 시 임시 머티리얼 인스턴스로 지정한 추가 발광 파라미터만 조절한다.
타격 시도·시전 취소·사망·전투 종료 시 원래 머티리얼로 돌아간다.
기본 발광 RuneGlowStrength와 별도 SkillGlowStrength를 더한 머티리얼이라면
Strength Parameter는 SkillGlowStrength로 지정한다. 두 검에 같은 이름의 파라미터가 있어야 한다.
기본 발광만 있고 추가 발광 파라미터가 없는 재질은 코드가 자동으로 노드를 만들지 않는다.

교차 베기의 물리·마법 피해는 기존 공통 효과 경로를 사용하며 동일 대상·시전의 Impact는 한 번만 재생된다.
대상이 시전 중 죽으면 다른 적에게 넘어가지 않고 불발된다. 불발도 추가 발광을 해제한다.
자동 검사는 타격·상태·연출 요청을 확인한다. 머티리얼 발광과 NS의 실제 외형은 Play에서 확인한다.

## 저장된 에셋 확인

- AM_Spellblade_Attack에는 이미 AttackHit 두 개가 있다.
- AM_Spellblade_Skill에는 SkillHit 한 개가 있고, 스킬 BP의 Cast Montage와 Use Anim Notify도 지정돼 있다.
- 두 검 머티리얼 모두 SkillGlowStrength와 SkillGlowColor 파라미터가 있다.
- 스킬 BP의 State → Glow → Strength는 현재 0이므로 추가 발광을 보려면 값을 올린다(예: 30).
- Cast Start / Impact 사운드는 지정돼 있고 Impact Effect는 비어 있다. 다음 작업에서 NS를 지정한다.
- 스킬 몽타주에도 Play Sound Notify가 있으므로, 같은 타격음을 Impact Sound와 함께 중복 지정하지 않는다.
