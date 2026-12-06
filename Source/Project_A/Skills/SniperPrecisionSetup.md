# 저격수 4타 강화 연출

`/Game/BluePrints/Units/Cost4/Sniper/BP_Skill_SniperPrecision`의 클래스 기본값에서 설정한다.

| 항목 | 설정 |
|---|---|
| Precision Shot → Shot Interval | 4 |
| Projectile → Projectile Mesh | 전용 메시가 있으면 지정. 비우면 평타 메시 사용 |
| Projectile → Projectile Material | 강화탄 발광 머티리얼 `M_SniperArrow` |
| Projectile → Projectile Scale Multiplier | 기존 평타 Scale에 곱하는 배율. 기본 `(2,2,2)` |
| Projectile → Projectile Rotation Offset | 기존 평타 메시 회전에 추가하는 회전 |
| Projectile → Projectile Trail System | 강화탄 전용 꼬리. 비우면 평타 꼬리 사용 |
| Presentation → Release → Sound | 4타 발사음 |
| Presentation → Impact → Effect | `NS_SniperPrecisionImpact` |
| Presentation → Impact → Sound | 4타 적중음 |
| Presentation → State → Glow | 세 번째 발사 직후부터 네 번째 발사까지 무기 발광 |

Glow의 Anchor는 실제 무기 메시가 붙은 Main Hand / Off Hand 또는 Auto Weapon으로 설정한다.
Strength Parameter는 무기 머티리얼의 스칼라 파라미터 이름과 일치시킨다(예: `SkillGlowStrength`).
Strength는 우선 30으로 확인한다. 색을 BP에서 지정하려면 Color Parameter도 머티리얼 벡터 파라미터 이름과 맞춘다.
강화탄 자체의 ShotColor / ShotIntensity는 지정한 투사체 머티리얼 또는 머티리얼 인스턴스에서 조절한다.

전용 메시를 지정하고 Projectile Material을 비우면 그 메시의 원래 머티리얼을 사용한다.
전용 메시 없이 머티리얼만 지정하면 평타 메시의 머티리얼을 강화탄에서만 교체한다.
발사음·적중음을 비우면 기존 평타 사운드 경로를 유지한다.
4타 발사음이 있으면 `Unit Swing Sound` Notify의 일반 발사음은 해당 공격 동안 생략한다.
몽타주의 별도 `Play Sound` Notify는 이 제어를 거치지 않으므로 중복음이 있으면 확인한다.

현재 `AM_Sniper_Attack`에는 `Play Sound` Notify가 있다. 이 몽타주에서 기존 Notify를 선택해
Sound, Volume Multiplier, Pitch Multiplier와 시간 위치를 확인한 뒤 같은 위치에
`노티파이 추가 → Unit Swing Sound`를 넣는다. 새 Notify의 Default Sound에 기존 소리를 넣고
Volume Multiplier / Pitch Multiplier도 옮긴 다음 기존 Play Sound Notify는 제거한다.
이후 일반탄은 DT Swing Sound(비어 있으면 Default Sound), 4타는 Release Sound를 사용한다.
일반탄에도 해당 소리를 유지하려면 Default Sound를 반드시 옮긴다.

저장된 스킬 BP를 읽어 확인한 Shot Interval은 4, Scale Multiplier는 `(2,2,2)`다.
Projectile Material은 아직 비어 있으므로 위 슬롯에 사용자 머티리얼을 지정해야 한다.

카운터는 실제 발사 성공 시 증가한다. 발사 전 취소·기절·발사 실패는 준비 상태를 유지한다.
발사한 뒤 빗나가거나 대상이 죽으면 이미 사용한 4타를 돌려주지 않는다.
비행 중인 탄의 외형과 적중 연출은 발사 당시 설정을 보관한다.
사망·전투 종료 시 발광을 제거하고 새 전투에서는 카운터를 초기화한다.

코드 자동 검사는 카운터·연출 요청·투사체 데이터의 연결을 검증한다.
크기·밝기·소리 및 실제 BP 투사체 렌더링은 에셋 지정 후 Play에서 확인한다.
