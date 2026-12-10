# 1~3코스트 스킬 공통 연출 설정

## 방어력·마법 저항력 감소 아이콘 위치

`BP_UnitBase → StatusVisualRoot → ArmorBreakIcon / MagicResistBreakIcon`에서 Sprite, 상대 위치, 크기를 조절한다. StatusVisualRoot는 실행 중 유닛 회전과 분리되고 카메라의 수평 오른쪽 방향을 X축으로 사용한다. 따라서 상대 X가 음수이면 화면 왼쪽, 양수이면 화면 오른쪽에 표시되며 유닛 이동은 따라간다. Z는 높이, Y는 수평 깊이 방향이다. 기절 Niagara도 같은 표시 루트 아래에서 기존 설정을 유지한다.

스킬 BP의 **클래스 디폴트 → Presentation → Presentation**에서 지정한다. 기본값은 비어 있으므로 기존 BP/몽타주 연출은 그대로 재생된다. 기존에 완성한 기사·마법사·궁수를 새 설정으로 옮길 필요는 없다.

## 공통 슬롯

| 슬롯 | 재생 시점 |
|---|---|
| Cast Start | 시전 시작, 시전자 위치 |
| Release | 실제 효과 발동/투사체 발사. 행동당 한 번 |
| Impact | 실제 피해 적용 성공 시 피해자 위치. 같은 대상/행동 중복 방지 |
| Applied | 보호막·버프·저주가 실제로 부여된 대상 / 견습용사 내려찍기 시전 시작 |
| Healing | 실제 회복량이 0보다 클 때 회복 대상. 지속 회복 틱은 소리 제외 |
| Move Start / Move End | 도적·그림자 무희의 출발/도착 위치. Vanish Seconds 간격을 두고 재생하며 제자리 급습도 지원 |
| Area Preview | 흑깃의 실제 예약된 피격 타일 각각 |
| Area Impact | 흑깃 범위 중심 / 방향 근접기의 정면 타일에서 한 번 |
| State → Loop | 실제 상태가 유지되는 동안 대상에 부착할 Niagara |
| State → Glow | 실제 상태가 유지되는 동안 무기/몸체 머티리얼의 발광 파라미터 |

각 Cue에서 Effect(Niagara), Sound, Anchor, Offset, Rotation, Scale, Volume, Pitch를 정한다. `Follow Unit`을 켜면 일회성 이펙트를 선택한 부위에 부착한다. 끄면 발동 당시 월드 위치에 남는다. 소리는 해당 위치에서 한 번 재생한다.

State의 Loop는 항상 부착한다. 지속 재생되는 Niagara 에셋을 사용한다. Loop 안의 Sound는 사용하지 않으며, 부여음은 Applied 또는 Release에 넣는다. 보호막 소진, 버프 만료/제거, 견습용사 내려찍기 타격/시전 취소, 대상 사망, 전투 종료 시 지속 이펙트와 발광을 정리한다. 시전자 행동이 끝났다는 이유로 대상의 버프 연출을 지우지는 않는다.

광역 대상에 Impact/Applied는 각각 보이되, 소리는 기본적으로 행동당 한 번이다. `Impact Sound Once Per Action`/`Applied Sound Once Per Action`으로 조절한다. Area Impact에 유효한 소리가 있으면 같은 행동의 피해자별 Impact 소리는 생략한다.

## 유닛별 배치

| 코스트 / 유닛 | 지정할 슬롯 |
|---|---|
| 1 기사 | Release 또는 Applied: 보호막 부여음 / State: 실제 보호막 유지 표시 |
| 1 마법사 | Cast Start 또는 몽타주: 기 모으기 / Release: 발사 / Impact: 폭발·명중음 |
| 1 궁수 | Release/Applied: 속사 발동음 / State: 활 Niagara와 발광. 기존 속사 전용 설정도 계속 지원 |
| 1 견습용사 | Applied: 시전 시작 슈웅 / State.Glow: 시전부터 내려찍기까지 검 발광 / Impact: 실제 타격 쾅·섬광 / Healing: 실제 자기 회복 |
| 2 도적 | Move Start/End: 이동 바람·잔상 / Release: 찌르기 / Impact: 적중 섬광·소리 |
| 2 바바리안 | Area Impact: 정면 중심의 흙먼지·돌·충격음 / Impact: 피해자별 짧은 섬광 |
| 2 주술사 | Release: 저주음 한 번 / Applied: 대상별 보라 섬광 / State.Loop: 저주 유지 문양·연기 |
| 2 사제 | Healing: 실제 회복 대상의 빛 원·입자·회복음 |
| 2 무도가 | Release/Applied: 방어 발동음·섬광 / State: 실제 방어 버프 동안 기운 |
| 3 성기사 | Release: 성스러운 부여음 / Applied: 자신과 선택된 아군의 부여 섬광 / State: 실제 보호막 |
| 3 흑깃 | Release: 화살비 발사 / Area Preview: 예약 타일 예고 / Area Impact: 중앙 충격음·이펙트 / Impact: 실제 피해자 섬광 / State: 방어 감소 유지 표시 |
| 3 제국 사제 | Release: 축복음·시전자 파동 / Applied/State: 아군 축복 오라 / Healing: 실제 회복 틱 입자, 틱 소리 없음 |
| 3 번개 마법사 | Cast Start: 전기 충전 / Impact: 실제 대상 낙뢰·천둥 / State: 기절 유지 표시 |
| 3 창병 | Release: 찌르기 동작 소리 / Area Impact: 창끝 방향 섬광 / Impact: 실제 피해자 섬광·적중음 |

BP에서 Execute/ApplyImpact를 재정의하면 **부모 호출이 유지되어야** 공통 경로가 실행된다. 동일한 순간의 소리를 기존 BP나 몽타주에서도 재생하고 있다면 새 슬롯과 함께 중복 지정하지 않는다. 견습용사의 기존 진화 적중음/이벤트도 유지되므로 이동 시 한쪽에서만 소리를 지정한다.

## 무기 발광

머티리얼 Emissive에 Scalar Parameter를 연결한다. `State → Glow → Strength Parameter`는 그 이름과 정확하게 일치해야 한다. 기본 이름은 `SkillGlowStrength`, 기존 궁수 머티리얼이 `RapidFireGlow`라면 그 이름을 입력한다. Strength는 0보다 크게 설정한다. Color Parameter는 선택 사항이며 None이면 머티리얼 색을 유지한다.

Anchor는 Main Hand/Off Hand/Body를 명시하는 편이 확실하다. Auto Weapon은 메시가 있는 Main Hand를 우선하고 없으면 Off Hand를 선택한다. 유닛마다 독립 MID를 만들며, 종료 시 원래 머티리얼로 되돌린다. 공통 State를 지정한 궁수는 기존 속사 전용 지속 연출 대신 공통 State를 사용하여 이중 발광을 피한다.

## 도적·그림자 무희의 사라짐과 도착 후 공격

스킬 BP 클래스 디폴트 → **Ambush → Vanish → Vanish Seconds**가 실제로 사라져 있는 시간이며 기본 0.25초다. 기존 시전(Cast Seconds 또는 분리 시전 설정)이 발동하면 Move Start를 재생하고 몸체·무기·상태 위젯을 숨긴다. Vanish Seconds 후 착지와 재등장을 처리하고 Move End를 재생한다. 0이면 기존 즉시 착지 방식이다.

제자리 급습도 같은 위치에서 출발 → 사라짐 → 도착을 순서대로 처리한다. 사라지는 동안 원래 타일 점유를 유지하고 도착 시 착지 칸을 다시 확인한다. 그동안 새 공격 대상에서는 제외되지만 이미 시작된 공격·투사체의 피해를 막는 무적은 아니다. 그림자 무희는 기존 시전 중 은신과 도착 대상 재선택 규칙도 유지한다.

전투 종료·사망·행동 취소 시 숨김을 원래 값으로 복구한다. 도적의 대상이 사라지거나 착지할 수 없으면 원래 위치로 재등장하고 피해를 주지 않는다. 그림자 무희는 도착 시 유효한 대상을 다시 찾는다. 원래부터 숨겨져 있던 부위는 복구 시에도 숨김을 유지한다.

`Arrival Attack Seconds`는 **재등장 이후** 실제 공격 피해까지의 시간이다. 기본 0으로 도착 즉시 적중한다. `Arrival Attack Montage`는 재등장 후 원래 속도로 재생한다. 사라짐 시간과 공격 지연/몽타주가 끝나기 전에 행동이 조기 종료되지 않도록 유지한다. 중단/사망/전투 종료나 대상 이탈 시 예약 피해를 취소한다. 이동 자체는 도착 순간 위치를 바꾸며 이동 보간은 추가하지 않았다.

## 화살비와 이동 Niagara 파라미터

Area Preview는 각 타일마다 `User.Duration`(float, 실제 피격까지 시간)을 전달한다. 예약 피격 또는 전투 종료 시 컴포넌트를 제거한다. Move Start/End는 `User.MoveStart`와 `User.MoveEnd`(Vector3, 월드 좌표)를 전달한다. 사라짐 간격이 있으면 출발 이펙트의 MoveEnd는 출발 당시 예상 착지 위치이고, 도착 이펙트에는 실제 착지 위치를 전달한다. 필요하면 Niagara에서 동일한 User Parameter를 만들어 사용한다.

## 검증 범위

네이티브 자동 검사는 상태 수명·회복량 조건·소리 요청 중복·직접 내려찍기 시전/타격/취소·도적 지연 피해/취소를 검사한다. Niagara 모양, 머티리얼 밝기, 실제 오디오 믹스는 에셋을 지정한 뒤 에디터 전투에서 확인해야 한다. 이 문서의 연결은 1~3코스트 범위이며 4~5코스트 연출 전체를 완료한 뜻은 아니다.
