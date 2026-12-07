# C++ 전투 HUD 설정과 확인

## 피해 종류 표시

피해량 패널의 범례·분할 막대·상세 툴팁에는 물리와 마법만 표시한다. 표시 피해량·비율·정렬 기준도 물리+마법 합계다. 내부 전투 피해 종류와 원본 기록은 유지한다.

## 아이콘 크기

`DA_BattleHUDStyle → Layout → Icons`에서 `Unit Info Skill Icon Size`(유닛 정보창), `Skill Description Icon Size`(스킬 설명 카드), `Hover Tooltip Icon Size`(일반 호버 툴팁)를 조절한다. 기본 48이며 16~96 범위다. 제목 위치·설명 카드 높이·스킬 행 간격도 같이 조절된다. 장착 아이템 설명 카드의 아이콘은 기존 크기를 유지한다.

## 라운드 정보와 피해량 패널 (2026-12-06)

오른쪽 위 라운드·배치 인원과 그 아래 피해량을 별도 배경 패널로 표시한다. 총 피해량 하단 합계는 제거한다. 피해량 패널은 여섯 유닛이 스크롤 없이 보이는 높이를 최소로 확보하고, 일곱 이상일 때만 스크롤한다. `DA_BattleHUDStyle → Layout → Meter Size`는 피해량 패널 크기이며, 최소 높이보다 큰 Y값은 그대로 적용한다. `Meter Margin`은 전체 묶음의 오른쪽·위 여백, `Round Meter Gap`은 두 패널 사이 간격이다. 라운드 패널 높이는 해당 폰트 크기에 맞춰 계산한다.

## 상점 코스트 테두리 (2026-12-06)

`DA_BattleHUDStyle → Style → Shop Cost`에서 `Cost 1 Border`~`Cost 5 Border`를 조절한다. 기본은 회색/초록/파랑/보라/금색이다. `Shop Cost Border Width` 기본값은 3이며 `Shop Cost Hover Highlight`는 호버 시 밝아지는 정도(기본 0.3)이다. 코스트는 유닛 정의의 Cost를 사용한다. 일반 상점의 유닛 카드 바깥 테두리에만 적용하며 가격·초상화·배경은 기존 표시를 유지한다. 보상 카드와 빈 슬롯도 기존 스타일을 유지한다. 저장 후 Play를 다시 시작하면 적용된다.

## 마우스 커서 이미지 (2026-12-06)

`DA_BattleHUDStyle → Cursor → Cursor Icon`에 투명 배경 텍스처를 지정한다. `Cursor Size`는 기본 48×48이며 `Cursor Hotspot`은 이미지 안에서 클릭되는 기준점(0~1)이다. 화살촉이 왼쪽 위 끝이면 0,0, 이미지에 여백이 있으면 화살촉이 있는 비율로 맞춘다. 비워두면 기본 커서가 유지된다. 저장 후 Play를 다시 시작하면 적용된다. 이미지 임포트는 UserInterface2D 압축 / UI 텍스처 그룹을 권장한다.

## 설명 카드 여백과 드래그 높이 (2026-12-06)

`DA_BattleHUDStyle → Layout → Unit Info → Description Padding`에서 스킬·장착 아이템 설명 카드의 Left / Top / Right / Bottom 안쪽 여백을 조절한다. `Description Card Spacing`은 카드 사이 세로 간격이다. 여백을 포함해 줄바꿈과 카드 높이를 계산한다. 값은 HUD 기준 해상도 단위이며 0~64 범위로 적용된다.

유닛 드래그는 배치 표면 높이를 유지한다. 이전 `Unit Drag Height Offset` 값은 BP 호환용으로 남아 있지만 드래그 높이에 적용하지 않는다.

## 전투 시작 시 대기석 자동 배치 (2026-12-06)

전투 시작 버튼/Enter 요청 시 준비 단계의 남은 출전 한도를 대기석 왼쪽(Slot Index 오름차순)부터 채운다. 보드는 Row 0의 Column 0→4 순서이며 그다음 Row 1의 Column 0부터 이어진다. 기존 수동 배치는 이동하지 않고 점유된 칸·이동 불가 칸·예약 칸은 건너뛴다. 유닛이나 빈 칸이 부족하면 가능한 만큼만 배치한다. 자동 배치 후의 진형을 저장하므로 다음 라운드 복구에도 포함된다. 보상 선택 중·드래그 중·배치 잠금 상태에는 자동 배치하지 않는다.

`AutoBattleGameMode → Auto Deploy Waiting Units`는 준비 단계에서 같은 규칙을 호출하는 BP용 함수다. 일반 게임 진행은 직접 연결할 필요 없이 기존 시작 경로에서 호출한다.

## 직접 작성하는 스킬 설명 (2026-12-06)

각 스킬 BP 클래스 디폴트 → UI → Description에 문구와 `{DAMAGE:0}`, `{AD_RATIO}%`, `{DURATION}` 등의 포맷을 작성한다. UI → Tooltip → Append Automatic Tooltip Stats를 끄면 기존 자동 수치 설명을 추가하지 않는다. Show Tooltip Header도 끄면 액티브/패시브·마나 줄까지 직접 구성할 수 있다. 기존 BP의 문구나 체크값은 자동 변경하지 않는다. 전체 포맷, 실제 필드명, 스킬별 복사 예시는 [SkillTooltipFormats.md](SkillTooltipFormats.md)에 정리했다.

## 에디터 폰트 크기 설정 (2026-12-06)

`/Game/BluePrints/Widget/DA_BattleHUDStyle → Fonts`에서 크기를 바꾼다. 값은 Reference Size 기준이며 화면에는 기존 HUD 배율을 적용한다. 기존 Style → Font는 글꼴 종류에 사용하며 크기는 아래 항목별 값을 사용한다.

| 항목 | 적용 위치 |
|---|---|
| Unit Info Fonts | 유닛 이름, 별, 체력/마나 라벨·숫자, 메타 정보, 능력치 라벨·숫자, 스킬 요약 이름·종류 |
| Skill Description Fonts → Title / Body | 펼쳐진 스킬 설명 제목 / 본문 |
| Item Description Fonts → Title / Body | 펼쳐진 장착 아이템 설명 제목 / 본문 |
| Inventory Fonts | 아이템 보관함, 개수, 전투 시작·설정 버튼 |
| Damage Fonts | 라운드, 배치 인원, 피해량 행과 합계 |
| Shop Fonts | 상점·보상 제목, 카드 이름·보조 문구, 가격, 판매 영역 |
| Tooltip Fonts | 보관함 아이템·피해량 등 일반 호버 툴팁 제목 / 본문 |
| Audio Fonts / Result Fonts | 사운드 설정 창 / 라운드 결과 창 |

`Auto Shrink Description Fonts`는 설명 카드 묶음이 화면보다 길 때 본문을 자동 축소한다. `Minimum Description Font Size`는 그 하한이며, 원래 지정한 본문 크기가 더 작으면 지정한 크기를 유지한다. 체크를 끄면 지정 크기를 그대로 사용한다. 폰트에 맞춰 설명 줄바꿈과 카드 높이를 다시 계산하며, 화면을 넘는 분량은 마지막 줄을 생략한다. 기본 정보창도 폰트에 맞춰 행 간격과 크기를 확보한다. 상점·피해량 등 고정 패널에서 큰 글자를 쓰려면 Layout의 패널 크기도 함께 조절한다.

저장한 다음 Play를 다시 실행하면 적용된다. 개별 숫자 조절에는 C++ 빌드가 필요 없다. 기존 데이터 에셋에 저장한 사운드·이미지·색상·배치 값은 유지한다.

## 화염구 캐스팅 대상 사망 (2026-12-06)

`BP_Skill_MageFireball → Cast Timing → Retarget On Cast Target Death`는 기본으로 켜진다. 캐스팅 중 대상이 죽으면 사거리 안에서 살아 있고 공격 가능한 다른 적을 찾아 방향과 발사 대상을 바꾼다. 기존 캐스팅 시간·Action Id를 유지하고 마나를 추가 소모하지 않는다. 타이머/Notify 발사 모두 적용한다. 대체 대상이 없으면 발사 시 마나를 원래 값으로 돌려주고 다음 유효한 시전 기회에 사용한다. 발사된 투사체는 대상이 고정된다. 이 옵션을 켜지 않은 다른 스킬의 기존 대상 소멸 처리는 유지한다.

## 유닛 호버 정보창 (2026-12-06)

유닛 호버 0.2초 후 작은 기본 정보창과 별도 스킬/아이템 설명 카드들을 함께 표시한다. 호버를 벗어나거나 드래그를 시작하면 바로 닫으며 정보창 자체는 월드 클릭을 가로채지 않는다. 기본 창은 유닛 가까이에, 설명 카드는 그 바깥쪽에 배치한다. 장착 아이템마다 카드가 하나씩 추가되며 빈 슬롯은 그리지 않는다. 긴 묶음은 위로 올리고 필요한 경우 본문 글자 크기를 줄여 화면/상점 영역 안에 유지한다.

`DA_BattleHUDStyle → Layout → Unit Info`에서 `Unit Hover Delay`, `Hover Info Width`(기본 380), `Unit Detail Width`(기본 320)를 조절한다. 현재 작은 기본 창의 크기는 이 새 항목들을 사용하며 기존 Info Size / Equipped Item Size는 호버 창에 적용하지 않는다. 스킬/아이템 카드를 따로 호버할 필요는 없다.

룬 검사 패시브의 자동 이름은 쌍검술이며 실제 AD/AP 계수로 계산한 첫 타 물리 피해와 두 번째 마법 피해를 표시한다. BP의 UI Display Name / Description을 직접 지정한 경우 해당 문구가 우선한다.

## 보상 선택 중 다음 라운드 미리보기 (2026-12-06)

R1~R4 승리 후 참가 유닛을 복구하고 다음 라운드 적 편성을 생성한 뒤 보상 카드를 연다. 오른쪽 라운드 표시는 다음 라운드이며 `배치 인원 현재 / 한도`도 다음 라운드의 Max Deployed Units를 사용한다. 보상 후보와 클리어 골드는 완료한 라운드의 DT 설정을 유지한다. 보상 수령 후 준비 단계로 진입할 때는 미리 생성한 적을 다시 생성하지 않는다.

머리 위 장착 아이템은 `BP_UnitBase → 클래스 디폴트 → Unit → Status Widget → Status Item Icon Size`에서 크기를 조절한다. 기본 36이며 위젯 높이와 너비도 맞춰 세 아이콘이 잘리지 않게 한다.

상태 이미지 위치: `/Game/BluePrints/Units/UnitBase/BP_UnitBase`의 컴포넌트 `ArmorBreakIcon`(방어력 감소), `MagicResistBreakIcon`(마법 저항력 감소)을 선택하고 Sprite에 Texture2D를 지정한다. 위치와 Scale은 컴포넌트 Transform에서 조절한다. Hidden In Game은 유지하며 C++가 효과 적용/해제에 맞춰 토글한다.

## 마지막 라운드와 아이템 설명 (2026-12-06)

`DT_Rounds → R5 → Reward Pool`은 비워도 된다. 5라운드는 보상 풀 검사를 생략하며, 승리 연출이 끝나면 보상 선택 없이 최종 승리 결과로 전환한다. R5의 적 편성·출전 한도·전투 시간·상점 확률은 기존대로 사용한다. R1~R4는 유효한 서로 다른 보상 후보가 최소 4개 필요하다. 가중치 0인 후보는 비활성으로 처리한다.

아이템 툴팁은 등급과 `DT_Items → Description`을 표시한다. Description이 비어 있을 때만 Bonuses에서 능력치 문구를 생성한다. 실제 능력치 적용은 Bonuses를 그대로 사용하므로 설명을 직접 수정한 경우 수치도 별도로 맞춘다.

`/Game/BluePrints/Widget/DA_BattleHUDStyle → Icons → Gold Icon`에 골드 텍스처를 지정한다. 골드 보상 카드의 그림과 상점 보유 골드·유닛 가격·새로고침 비용·판매 가격에 공통 적용한다. 작은 금액 표시는 아이콘 + 숫자로 표시하며, 슬롯이 비어 있으면 기존 골드 문구를 사용한다. PNG를 임포트한 Texture2D 에셋을 지정하면 된다.

## 거래/결과음과 볼륨 저장 (2026-12-06)

`/Game/Audio/DA_BattleAudioSettings → Sounds`에 음원을 지정한다.

| 항목 | 재생 시점 |
|---|---|
| Purchase Sound | 유닛 구매 성공 |
| Sale Sound | 유닛 판매 성공 |
| Equip Sound | 아이템 장착 성공 |
| Reroll Sound | 유료 새로고침 성공 |
| Reward Sound | 보상 수령 성공 |
| Victory Sound | 라운드 승리 확정 |
| Defeat Sound | 패배/시간 초과 확정 |

실패하거나 중복 요청이 거절되면 성공음을 재생하지 않는다. 결과음은 전투마다 한 번만 요청한다.
빈 사운드 슬롯은 무음이다. `Cue Volume`은 이 전용 효과음들의 기본 볼륨이다.

왼쪽 아이템 패널의 **설정** 버튼에서 전체/BGM/전투 효과음/UI 볼륨을 조절한다.
슬라이더 드래그 중 바로 반영하고, 놓거나 창을 닫을 때 `ProjectA_AudioPreferences` SaveGame 슬롯에 저장한다.
다음 실행에서도 불러오며 맵 이동 중에는 GameInstance Subsystem이 유지한다. ESC로 설정 창을 닫을 수 있다.
기본값 복원은 `DA_BattleAudioSettings → Default Volumes` 값을 사용한다.

Routing과 `/Game/Audio/SC_BattleMusic`, `SC_BattleUI`, `SM_BattleVolumes`는 자동 연결되어 있다.
전투 효과음은 기존 엔진 Master/자식 클래스 경로를 사용하고, 음악과 UI는 별도 클래스에 연결한다.
UI 볼륨에는 클릭/호버·거래·결과음이 포함된다. BGM 액터 Volume과 HUD Style UI Sound Volume은 각 재생의 기본 믹스 볼륨이다.
`/Game/Audio`는 패키징 시 포함하도록 설정했다. 음원 선택과 실제 청음은 에디터에서 진행한다.

## UI 사운드와 배경음악 (2026-12-06)

`/Game/BluePrints/Widget/DA_BattleHUDStyle → Audio`에서 `Hover Sound`, `Click Sound`, `UI Sound Volume`을 지정한다.
Sound Wave와 Sound Cue를 사용할 수 있다. 빈 슬롯과 볼륨 0은 무음이다.
호버는 활성 항목에 새로 들어갈 때 한 번, 클릭은 활성 항목을 왼쪽 버튼으로 누를 때 한 번 재생한다.
위젯 갱신마다 호버음을 반복하지 않으며, 비활성 버튼과 빈 패널 클릭에는 소리가 없다.

배경음악은 `/Game/BluePrints/Audio/BP_BattleMusic`을 레벨에 한 개 배치해 설정한다. C++ 부모는 `BattleMusicActor`다.

- `Music`: 재생할 음원. 비어 있으면 재생하지 않는다.
- `Volume`: 배경음악 볼륨, 기본 0.35.
- `Auto Play`: 맵 시작 시 자동 재생.
- `Loop`: 곡이 끝나면 다시 재생. 음원 자체의 반복 설정을 사용해도 된다.
- `Fade In Seconds / Fade Out Seconds`: 시작/정지 시 볼륨 전환 시간.
- `Play Music / Stop Music`: BP에서 수동 제어할 때 호출한다.

이 액터는 거리 감쇠 없는 2D 음악을 재생하고, 맵 종료 시 함께 정지한다. UI 사운드와 별도로 볼륨을 조절한다.
타이틀 맵과 전투 맵에 각각 배치하면 다른 음악을 지정할 수 있다. 음원은 자동 지정하지 않는다.

## 성급별 판매가 (2026-12-06)

기본 판매가는 1성=기본 가격, 2성=1코스트는 3골드, 2~5코스트는 `기본 가격 × 3 - 1골드`이다.
2성 판매가는 1~5코스트 순서로 3/5/8/11/14골드이며, 표시 견적과 실제 지급 모두 같은 함수를 사용한다.
Economy의 One Star / Two Star Refund Rate는 이 기본 판매가에 곱할 추가 배율이다. 기본값 1을 유지한다.

## 아이템 등급별 랜덤 보상 (2026-12-06)

- `DT_Items → Rarity`: 일반 / 희귀. 기존 행의 기본값은 일반이다.
- 희귀 아이템은 별도 행으로 만들고 `Bonuses`에 원하는 높은 수치를 직접 입력한다. 등급 자체가 배율을 적용하지 않는다.
- `DT_Rounds → Reward Pool → Kind = RandomItem → Random Item Rarity`: 추첨할 등급을 지정한다.
- 일반/희귀 랜덤 보상은 같은 라운드에서 서로 다른 후보로 등록할 수 있다. 지정한 등급의 후보가 없으면 설정 검증에서 거부한다.
- 일반 1개는 실제 아이템을 미리 표시한다. 희귀 1개는 `랜덤 희귀 아이템`으로 표시하고 선택 전까지 이름/아이콘/효과를 숨긴다. 결과는 생성 시 고정한다.
- 처치 드롭은 기존 `Can Drop On Kill` 규칙을 유지한다. 희귀를 보상 전용으로 쓰려면 이 체크를 해제한다.

`Kind = 랜덤 아이템 2개 (미공개)` / `RandomItemPair`는 선택 전까지 아이템 이름과 효과를 공개하지 않는 묶음이다.
같은 `Random Item Rarity`로 일반/희귀를 지정하고, 해당 등급에서 중복을 허용해 2개를 추첨한다.
카드에는 등급과 수량만 표시한다. 내용은 생성 시 고정하며 수령 시 두 개를 한 번에 지급한다.
`RandomItem` 한 개 보상은 일반이면 미리 공개하고 희귀이면 숨긴다. 특정 아이템을 직접 지정하는 `Item` 보상은 그대로 공개한다.

각 후보의 `Weight`는 상대적인 등장 가중치다. 0은 제외한다. 서로 다른 후보 4개를 중복 없이 뽑으므로,
유효한 후보가 4개뿐이면 모두 표시된다. 가중치로 빈도를 다르게 하려면 후보를 5개 이상 등록한다.

## 통합 HUD와 클릭/정보창 설정 (2026-12-06)

현재 네이티브 HUD는 전투 시작, 아이템 목록, 라운드/피해량, 유닛 정보, 상점/보상, 결과 표시를 함께 관리한다.
활성화 중에는 기존 BP BattleHUD와 독립 라운드 표시를 화면에서 제외한다. 라운드 진행 API는 그대로 사용한다.
전투 시작은 왼쪽 위이며 준비 시간은 양수일 때만 표시한다. 아이템 패널은 기본적으로 상점 위까지 늘어난다.

- HUD Style의 `Equipped Item Size`: 장착 아이템 한 칸 크기, 기본 128. 정보창 너비도 자동 확보한다.
- `Inventory Position / Size`, `Inventory Fill Height`: 왼쪽 패널 위치/너비 및 높이 자동 채움.
- `Meter Margin`: 라운드 제목과 피해량 패널 위치.
- `Increased Stat`: 현재 성급의 원본 능력치보다 증가한 값의 색. 장비와 전투 중 버프가 포함되며 만료 시 갱신된다.
- 컨트롤러의 `Unit Click Padding / Offset`: 1920x1080 기준 화면 클릭 여유와 위치 보정. Offset Y 음수는 위쪽이다.

클릭과 아이템 드래그 장착은 몸체 메시의 화면상 범위를 사용한다. 머리 위 여유를 포함하며, 겹치면 화면 중심에 가까운 유닛을 우선한다.

## 바로 실행

`AAutoBattlePlayerController`를 상속한 기존 컨트롤러의 **Battle UI → Use Native Battle HUD**는 기본으로 켜져 있다. 기존 AutoBattleGameMode 맵을 Play하면 C++가 HUD를 자동 생성한다. 새 WBP를 만들거나 마우스 BP 노드를 추가할 필요가 없다. 새 HUD가 실제로 화면에 생성된 동안에는 이전 Canvas 상점의 표시와 입력을 중단한다. 체크를 끄면 이전 UI/입력 경로를 사용한다.

## 구현 범위

- 왼쪽 아이템 보관함: 같은 종류는 수량으로 묶고 휠로 페이지 이동. 호버하면 실제 `FItemDefinition.Bonuses`와 Description을 표시한다.
- 유닛 클릭: 근처에 정보 패널을 고정한다. 체력/마나/보호막, 성급/코스트, 실시간 최종 능력치, 스킬과 장비를 표시한다. 스킬/장비에 호버하면 상세 설명이 뜬다. 빈 바닥, X, Esc, 라운드 전환/입력 잠금으로 닫는다. 전투 중 적도 조회할 수 있으며 배치 권한과 분리된다.
- 오른쪽 피해량: 현재 전투 아군을 합산한다. 물리/마법/고정 피해를 분리하고 실제 **체력+보호막 피해**를 센다. 초과 피해와 중복 요청은 제외한다. 사망 후 기록과 전투 종료 결과는 보존하고 다음 전투 시작에 비운다. 막대는 최대 피해 유닛 기준이며, 호버 중에는 순서가 움직이지 않는다. 목록이 길면 휠로 이동한다.
- 하단 상점: 초상화/이름/가격 카드, 갱신과 잠금, 현재 골드. 누른 시점의 목록 revision을 사용해서 갱신 중 다른 상품이 구매되는 것을 방지한다.
- 유닛을 실제로 드래그하면 상점 전체가 판매 영역으로 바뀐다. 놓으면 확인창 없이 기존 거래 API로 판매한다. 준비/보상 선택에는 허용된 아군, 전투 중에는 대기석 아군만 가능하다. 가격과 장비 반환은 기존 ShopTransactionManager가 관리한다. 실패하면 기존 위치를 복구한다.
- 기존 4개 보상 선택도 C++ 카드로 표시한다. 정해진/무작위 유닛·아이템·골드 보상을 기존 API로 요청한다.

2026-11-30 추가: 보관함 아이템을 누른 채 보드 아군에게 끌어 놓으면 기존 `RequestEquip`으로 장착한다. 아이콘이 커서를 따라가며, 실제 장착 성공 때에만 보관함에서 1개를 소모한다. 빈 바닥/적/슬롯 가득 참/전투·라운드 전환/캡처 해제 시에는 장착을 취소하고 아이템을 유지한다. Esc 또는 우클릭으로도 취소할 수 있다. 기존 규칙에 따라 준비·보상 선택 중 보드 아군에게 최대 3개까지 장착한다. 장비 해제 UI는 이번 변경에서 추가하지 않았다.

## 이미지 교체

현재 이미지가 없는 칸은 **이름 앞 글자가 들어간 임시 색상 타일**로 표시된다. 이미 지정된 아이템 아이콘은 그대로 사용한다. 사용자 BP/DT/아트 파일은 자동으로 덮어쓰지 않는다.

| 대상 | 에디터에서 지정할 곳 |
| --- | --- |
| 유닛 초상화 | DT_Units → 해당 유닛 → UI → Portrait |
| 아이템 아이콘/이름/효과 | 기존 아이템 DataTable → Icon / Label / Bonuses / Description |
| 스킬 아이콘/이름/설명 | 스킬 BP → 클래스 디폴트 → UI → Icon / Display Name / Description |
| 공통 임시 이미지 | 아래 BattleHUDStyle의 Default Unit Portrait / Default Item Icon / Default Skill Icon |

스킬 Description이 비어 있으면 기본 설명을 표시한다. 기본 Effects의 피해/회복/보호막/상태 수치와 1~3코스트 전용 스킬의 주요 수치는 현재 스킬 설정·성급·AD/AP를 읽는다. 설명에는 `{AD}`, `{AP}`, `{STAR}`를 넣어 현재 수치로 치환할 수 있다. 직접 작성한 설명에 고정 수치를 적으면 밸런스 변경 때 그 문구도 갱신해야 한다. 표시 피해는 대상 방어 적용 전 예상치다.

## 크기·위치·색 조절

1. 콘텐츠 브라우저 → 추가 → 기타(Miscellaneous) → 데이터 에셋(Data Asset) → **BattleHUDStyle** 선택.
2. 예: `DA_BattleHUDStyle`로 저장한다. 위치와 크기는 기본 1920×1080 기준이다. 화면 크기에 맞춰 비율을 유지해 배치한다.
3. 기존 플레이어 컨트롤러 BP의 클래스 디폴트 → Battle UI → **Battle HUD Style**에 지정한다.
4. Inventory Position/Size, Meter Size/Margin, Shop Size/Bottom Margin, Info Size, Tooltip Width와 Style 색상·Font를 조절한다. 비워 두면 코드 기본 스타일을 사용한다.

별도 BP 위젯 부모 변경이나 노드 배선은 필요 없다. 실제 메인맵의 기존 상단 HUD, 보상/결과 창과의 최종 위치는 Play에서 확인한다.

### 하단 밀착 상점과 왼쪽 리롤 배치

2026-11-30 기본 배치를 변경했다. 상점은 실제 뷰포트 좌우 전체를 채우고 하단 여백을 0으로 둔다. 16:9가 아닌 화면에서도 기준 영역 밖의 빈 여백까지 포함해 화면 끝에 붙는다. 리롤·잠금 버튼은 왼쪽에 세로 배치하고 유닛 카드는 그 오른쪽에 둔다. 아이템 목록 기본 위치는 `(24, 440)`, 크기는 `(100, 340)`으로 줄여 기존 왼쪽 전투 시작 UI와 겹치지 않도록 했다.

`DA_BattleHUDStyle`을 만들어 컨트롤러에 지정하면 **Layout → Shop**에서 다음을 조절할 수 있다. 현재는 UMG 디자이너에서 드래그 배치하는 구조가 아니라 Data Asset의 수치로 조절하는 구조다.

| 설정 | 용도 / 기본값 |
| --- | --- |
| Shop Fill Screen Width | 체크 시 화면 좌우 전체 채움 |
| Shop Side Margin | 좌우 여백, 0 |
| Shop Bottom Margin | 아래 여백, 0 |
| Shop Size | 전체 너비 모드에서는 Y가 높이, 기본 240 |
| Shop Reroll Position / Size | 상점 내부 리롤 위치 `(16,58)` / 크기 `(172,64)` |
| Shop Lock Position / Size | 잠금 위치 `(16,134)` / 크기 `(172,48)` |
| Shop Cards Left | 카드가 시작되는 X 위치, 204 |
| Inventory Position / Size | 아이템 목록 위치와 크기 |

이전에 만든 스타일 에셋이 있으면 저장된 값이 유지될 수 있으므로 위 설정을 그 에셋에서 맞춘다. 이번 변경은 사용자 BP/스타일 에셋을 자동 저장하지 않는다.

## 소스 연결

- `BattleHUDSubsystem`: 로컬 플레이어 HUD 생성, 기존 거래 매니저 탐색.
- `BattleHUDWidget`, `BattleHUDPanels`, `BattleHUDInventory`, `BattleHUDDraw`: 패널 배치/그리기/호버/버튼 입력.
- `BattleUIInput`: 읽기 전용 유닛 조회와 기존 드래그 → 판매 API 연결.
- `BattleHUDItemDrag`: 아이템 누름/드래그/취소, Slate 커서에서 월드 유닛 추적, 기존 장착 API 연결. UI 마우스 캡처 중에는 오래된 Viewport 마우스 좌표 대신 실제 Slate 커서를 사용한다.
- `BattleDamageMeter`: 전투 피해 스냅샷. ReceiveDamage에서 사망/라운드 종료 콜백 전에 기록한다.
- `BattleUIData`: 실제 아이템 능력치와 스킬 상세 텍스트.

## 팀원 UI 병합 (2026-12-02)

- `hongmin_`의 공통 UI/타이틀, DPI 비율 조절, 메뉴 및 대기석 합성 변경을 병합했다.
- 기존 맵은 현재 Battle HUD를 유지한다. `/Game/UITestMap/MainMap_Intergration1`에서는 팀원의 `ProjectBattleScreen`을 사용하며, 두 HUD가 함께 생성되지 않도록 분기한다.
- 기본 시작 맵은 `/Game/Main/TitleMap`이며 게임 시작 버튼은 `/Game/Main/MainMap_Intergration`을 연다. UI 테스트 전투 맵은 콘텐츠 브라우저에서 직접 열 수 있으며, 일시정지·결과 메뉴와 전투 시작 자동 배치를 확인하는 데 사용한다.
- 전투 중 대기석 유닛끼리 즉시 합성하는 규칙은 공통 거래 처리에 적용된다. 기존 합성 재료 연출용 위치 저장도 유지한다.
- 프로젝트 공통 DPI 설정이 변경되므로 기존 메인맵 UI와 다른 해상도에서의 최종 배치는 Play에서 확인한다.
- UE 5.7 Development Editor 빌드/링크 성공. `ProjectA.UI + ProjectA.Shop + ProjectA.Integration` 7개 검사 모두 성공(검사별 경고/실패 0). 기존 HUD 렌더 이미지도 확인했다. 결과는 `Saved/Automation/TeamUIMerge/index.json`, 빌드/검사 로그는 `Saved/TeamUIMerge`에 보관한다. 엔진 초기화 중 `Condition failed` 로그는 이전 11월 30일 검사 로그에서도 확인되며 이번 7개 검사 결과와는 구분한다. 팀원 타이틀/전투 테스트 맵의 직접 Play 및 메뉴/자동 배치 동작 확인은 남아 있다.

## 검증

2026-11-30 상점 하단 밀착·왼쪽 리롤·아이템 드래그 장착 변경 후 Development Editor 빌드/링크 성공. UI+Shop+Integration 관련 6개 검사가 모두 경고·실패 없이 통과했다. 1920×1080 / 1280×760 / 2560×1080에서 상점 좌우·하단 밀착과 아이템 목록/상점 간격, 아이템 장착 성공·보관함 1개 소모·잘못된 대상 취소·전투 전환 취소 시 보관함 유지, 기존 구매/보상/판매 및 Slate 렌더링을 검사했다. 최종 보고서: `Saved/Automation/ShopDockAndItemDragFinal/index.json`. 로그·렌더링 이미지: `Saved/ShopDockAndItemDrag`. 실제 메인맵의 전투 시작 WBP와 함께 띄운 화면 및 직접 마우스로 장착하는 Play 검증은 별도 확인한다.

2026-11-29 UE 5.7 Development Editor 빌드/링크 성공. GPU를 사용한 실제 Slate 패널/입력 영역 검사 `ProjectA.UI` 2개는 실패·경고 없이 통과했다. `NativePanels.png`, `NativeSkillTooltip.png`, `NativeRewards.png`, `NativeSaleBlocked.png`를 직접 열어 글자·배치·색을 확인했다.

전체 회귀 검사 `ProjectA.UI + Unit + Board + Shop + Integration`: 총 74개, 성공 70 / 경고 포함 성공 2 / 기존 실패 2. 실패는 이전부터 남은 `ProjectA.Unit.Skills.BehaviorBaseline`(기사/마법사 옛 기대값과 Rogue 행) 및 `MigratedAssets`(Rogue 행 누락)다. 새 UI, 판매 견적/기존 거래, 전투 중 적 조회와 배치 권한 분리 검사는 모두 통과했다. 경고 포함 성공은 기존 Board.MoveLifecycle와 렌더 데이터가 없는 테스트용 진화 메시 검사다.

최종 보고서: `Saved/Automation/NativeBattleUIVisualFinal/index.json`, `Saved/Automation/NativeBattleUIRegression/index.json`. 로그: `Saved/NativeBattleUI/Build.log`, `VisualFinal.log`, `Regression.log`.

검증 결과는 `Saved/NativeBattleUI` 및 `Saved/Automation/NativeBattleUI*`에 보관한다. C++ 빌드, 테스트용 월드의 거래/집계 검사, 네이티브 Slate 패널 렌더링과 실제 메인맵 Play 검증은 서로 구분한다. `Native*.png`는 테스트용 데이터로 그린 실제 C++ 패널이며 게임 맵을 촬영한 화면은 아니다.

실제 Play 확인 항목: 아군/적 클릭 후 스킬·장비 호버, 빈 바닥/X/Esc 닫기, 상점 구매·새로고침·잠금, 보상 선택, 아군 드래그 → 가격 확인 → 즉시 판매/장비 반환, 전투 중 보드 판매 금지·대기석 판매 허용, 라운드 종료 기록 보존과 다음 전투 초기화, 다른 해상도에서 기존 HUD와 겹침 여부.
