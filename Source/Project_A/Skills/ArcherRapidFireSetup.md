# 궁수 속사: 활 주변 지속 Niagara

1. 일반 Editor 빌드/재시작 후
   `/Game/BluePrints/Units/Cost1/Archer/BP_Skill_ArcherRapidFire`를 연다.
2. Class Defaults → Rapid Fire → Visual → Rapid Fire Effect System에 `NS_Archer_RapidFire` 지정.
3. 현재 궁수 DT의 활은 OffHand에 있다. 코드는 메시가 있는 OffHand를 우선하고 없으면 MainHand를 선택한다.
   Rapid Fire Socket Name=None이면 활 원점에 붙는다. Bow_L은 Body에서 활을 장착하는 소켓이며
   활 메시의 이펙트용 소켓과 다르다. 선택한 무기에 없는 소켓은 None으로 처리한다.
   Effect Offset은 활의 로컬 좌표 기준이며 미리보기/PIE를 보면서 중심을 맞춘다.
   Effect Scale은 우선 1,1,1로 시작한다.
4. Compile/Save 후 속사 발동을 확인한다. 기존 평타/스킬 피해 관련 BP 연결은 유지한다.

Niagara는 Local Space를 켜고 Infinite/Spawn Rate로 구성한다.
BP에서 별도 Spawn/Activate 노드나 고정 4초 Delay를 넣지 않는다.
코드는 버프가 실제 적용된 순간 활에 이펙트를 한 개 생성하고,
능력치 변경 알림에서 실제 버프가 남아 있는지 확인한다.
버프 갱신은 같은 컴포넌트를 유지하고, 만료/RemoveEffect/사망/StopCombat/라운드 초기화 시 제거한다.
System=None이어도 아래 머티리얼 발광은 별도로 사용할 수 있다.

## 활 머티리얼 발광

- 활에 적용된 M_Ranger의 RapidFireGlowColor(Vector) × RapidFireGlow(Scalar)를 Emissive Color에 연결한다.
- 머티리얼의 RapidFireGlow 기본값은 0으로 저장한다. 색은 RapidFireGlowColor에서 지정한다.
- 스킬 BP의 Rapid Fire → Visual → Rapid Fire Glow Strength는 기본 15다. 밝기가 부족하면 30~50으로 조절한다.
- 속사 적용 시 활의 해당 파라미터가 있는 슬롯에만 새 동적 머티리얼을 지정한다.
  몸체와 다른 궁수, 원본 머티리얼 에셋에는 값을 쓰지 않는다.
- 버프 갱신은 기존 동적 인스턴스를 유지한다. 만료/제거/사망/전투 종료 시 원래 슬롯을 복구한다.
- 발광 사용 중 다른 코드가 머티리얼을 바꿨다면 그 변경을 이전 머티리얼로 덮어쓰지 않는다.
- Rapid Fire Glow Strength=0이면 발광은 사용하지 않고 Niagara만 사용할 수 있다.
- 이 단계는 BP에서 별도 Set Scalar Parameter 노드를 추가하지 않는다. Apply Impact의 Parent 호출은 유지한다.

아직 실제 Niagara 표시·활 부착 위치·PIE의 사망/갱신/종료는 에디터 확인이 필요하다.
