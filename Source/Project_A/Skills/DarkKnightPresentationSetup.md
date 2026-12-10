# 흑기사 단죄: 검 발광과 대상 적중 연출

## 2026-12-08 도발·보호막 확장

기존 AD 피해·정면/양옆 3칸·기절은 유지한다. 시전 시작 시 AP 비례 보호막을 얻고, 실제 피해가 적용된 생존 대상에게 도발을 부여한다. 보호막은 타격이 빗나가거나 이후 시전이 중단되어도 유지한다.

같은 스킬 BP의 `Judgment` 항목에서 조절한다. `Taunt Seconds=3`, `Shield Seconds=4`다. 보호막은 팔라딘과 동일하게 `One Star Shield At 100 AP`와 `Two Star Shield At 100 AP`로 지정한다. 실제 양은 해당 성급 설정 × 현재 최종 AP / 100이다. 코드 테스트 기본값은 200/360이며, 기존 BP의 AP 배율은 1성 AP 100당 수치로 보존하고 2성은 그 1.8배로 이전한다. 같은 보호막은 합산하지 않고 남은 양과 새 양 중 큰 값으로 갱신한다.

`Judgment → Shield → Shield Presentation → Loop → Effect`에 보호막용 Niagara를 지정할 수 있다. 이 슬롯은 기존 `Presentation → State` 검 발광과 별개이며, 보호막 소진·만료·사망·전투 종료 시 정리한다. 비어 있어도 보호막 수치와 체력바는 동작한다.

도발은 일반 공격/이동 대상을 흑기사로 강제한다. 진행 중인 일반 공격·이동은 중단하지만, 이미 시작한 스킬과 발사된 투사체는 유지한다. 고유 스킬의 별도 대상 선택 규칙은 변경하지 않는다. 마지막으로 적중한 도발이 대상을 교체하고 시간을 갱신한다. 도발이 끝나거나 시전자가 전투에서 이탈하면 현재 위치에서 일반 대상 탐색을 다시 하며, 이전 공격 대상으로 강제 복귀하지 않는다.

스킬 BP의 설명은 위 수치를 읽는 토큰으로 갱신한다. 기존 피해·기절·모션·연출 설정과 DT 데이터는 유지하며, 저장 전 BP 원본은 `Saved/BlackKnightJudgmentBackups`에 보관한다.

관련 자동 검사: `ProjectA.Unit.Taunt.TargetLifecycle`, `ProjectA.Unit.DirectionalMelee.JudgmentShield`, 기존 `ProjectA.Unit.DirectionalMelee.LockedCastTiles`. 실제 연출 모습과 전투 감각은 PIE에서 확인한다.

2026-12-02 사용자 확정: 검이 시전 중 반짝이고 휘두르는 모션 후 맞은 적에게 짧은 폭죽 형태의 이펙트를 재생한다. 기절 표시는 나중에 공통 작업으로 진행한다.

## 설정

`/Game/BluePrints/Units/Cost4/BlackKnight/BP_Skill_BlackKnightJudgement` 클래스 디폴트:

- `Directional Strike → Cast → Cast Montage`: 흑기사에서 재생 가능한 스킬 모션. 타격 시점은 기존 Notify/타이머 설정을 따른다.
- `Presentation → State → Glow`: Anchor=Main Hand, Strength Parameter=SkillGlowStrength, Color Parameter=SkillGlowColor. Strength와 색은 사용자가 설정한다. 검 메시에는 해당 파라미터가 있는 머티리얼이 지정되어 있어야 한다. 머티리얼 기본 Strength는 0으로 둔다.
- `Presentation → Impact → Effect`: NS_BlackKnightImpact. 실제 맞은 대상마다 재생한다. 기본 제안은 Anchor=Body, Follow Unit=false이며 크기/Offset은 전투 카메라에서 조절한다.
- `Presentation → Impact → Sound`: 적중음. 기본 Impact Sound Once Per Action=true면 여러 적을 맞혀도 한 번 재생한다. Area Impact.Sound에 다른 소리를 지정하면 공통 중복 방지 규칙에 따라 대상별 적중음이 생략될 수 있다.
- 별도 범위 연출을 쓰지 않는 이번 구성에서는 Area Impact를 비워 둔다. 대상의 기절용 State/Applied 연출은 새로 추가하지 않았다.

## 동작

흑기사 BeginCast에서 공통 CastingUntilImpact 상태를 시작한다. 실제 타격 시도 후에는 후딜이 남아 있어도 발광을 정리하며, 취소·사망·전투 종료도 기존 공통 수명 처리를 따른다. 별도의 Delay나 BP MID 제어를 중복 추가할 필요가 없다.

실제 피해가 적용된 각 대상에게 PresentImpact를 호출한다. 처치된 적에게도 단발 적중 연출을 요청하고, 살아 있는 적에게만 기존 기절을 부여한다. 정면/양옆 타일, 피해 계수와 기절 지속시간은 변경하지 않았다. 중복 타격 Notify는 기존 행동 검사로 다시 적용되지 않는다.

## 검증

`ProjectA.Unit.DirectionalMelee.LockedCastTiles`에 검 발광 시작/타격 종료, 대상별 적중 요청, 행동당 적중음 1회, 처치 타격, 중복 Notify, 기절 중단과 전투 종료 시 발광 정리를 추가했다. 기존 세 방향 타격·창술사·기절 저항 검사는 유지한다.

빌드·자동 검사·읽기 전용 BP/머티리얼 설정 확인 결과는 `Saved/DarkKnightPresentation`에 보관한다. 자동 검사의 연출 요청/상태 수명 확인은 실제 Niagara 모양·밝기·모션 타이밍·오디오 믹스의 Play 검증과 구분한다. 사용자 BP/DT/머티리얼 에셋은 자동 저장하거나 덮어쓰지 않는다.

2026-12-02 결과: UE 5.7 Development Editor 빌드/링크 성공. DirectionalMelee + Presentation 6개 검사가 경고·실패 없이 모두 통과했다. 보고서: `Saved/Automation/DarkKnightPresentation/index.json`.

읽기 전용 에셋 확인: 스킬 BP의 Glow Strength=30, Anchor=Auto Weapon(메인 무기가 있으므로 Main Hand 선택), Strength Parameter=SkillGlowStrength. Color Parameter는 None이므로 스킬 BP의 Color 값 대신 머티리얼 기본 색을 사용한다. BP에서 색을 제어하려면 Color Parameter를 SkillGlowColor로 지정한다. M_BlackKnightSword에 두 파라미터가 모두 존재하며 Impact.Effect에는 NS_BlackKnightImpact가 지정되어 있다. Impact.Sound는 비어 있다. DT_Units.BlackKnight의 Main Hand는 BlackKnight_sword_2handed다. 이 확인은 실제 Play 재생 검증은 아니다.
