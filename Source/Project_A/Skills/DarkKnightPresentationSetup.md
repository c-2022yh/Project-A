# 흑기사 단죄: 검 발광과 대상 적중 연출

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
