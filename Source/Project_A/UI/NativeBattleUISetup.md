# C++ 전투 HUD 설정과 확인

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
- 타이틀 확인 맵은 `/Game/UITestMap/TitleMap`이며 시작 버튼은 위 UI 테스트 전투 맵으로 이동한다. 일시정지/결과 메뉴와 전투 시작 자동 배치는 새 전투 화면 경로에 연결되어 있다.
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
