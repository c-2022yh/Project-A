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

이번 요청에서 제외한 아이템 드래그 장착/해제 UI는 추가하지 않았다. 기존 `RequestEquip` / `RequestUnequip` 거래 API는 유지한다.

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

## 소스 연결

- `BattleHUDSubsystem`: 로컬 플레이어 HUD 생성, 기존 거래 매니저 탐색.
- `BattleHUDWidget`, `BattleHUDPanels`, `BattleHUDInventory`, `BattleHUDDraw`: 패널 배치/그리기/호버/버튼 입력.
- `BattleUIInput`: 읽기 전용 유닛 조회와 기존 드래그 → 판매 API 연결.
- `BattleDamageMeter`: 전투 피해 스냅샷. ReceiveDamage에서 사망/라운드 종료 콜백 전에 기록한다.
- `BattleUIData`: 실제 아이템 능력치와 스킬 상세 텍스트.

## 검증

2026-11-29 UE 5.7 Development Editor 빌드/링크 성공. GPU를 사용한 실제 Slate 패널/입력 영역 검사 `ProjectA.UI` 2개는 실패·경고 없이 통과했다. `NativePanels.png`, `NativeSkillTooltip.png`, `NativeRewards.png`, `NativeSaleBlocked.png`를 직접 열어 글자·배치·색을 확인했다.

전체 회귀 검사 `ProjectA.UI + Unit + Board + Shop + Integration`: 총 74개, 성공 70 / 경고 포함 성공 2 / 기존 실패 2. 실패는 이전부터 남은 `ProjectA.Unit.Skills.BehaviorBaseline`(기사/마법사 옛 기대값과 Rogue 행) 및 `MigratedAssets`(Rogue 행 누락)다. 새 UI, 판매 견적/기존 거래, 전투 중 적 조회와 배치 권한 분리 검사는 모두 통과했다. 경고 포함 성공은 기존 Board.MoveLifecycle와 렌더 데이터가 없는 테스트용 진화 메시 검사다.

최종 보고서: `Saved/Automation/NativeBattleUIVisualFinal/index.json`, `Saved/Automation/NativeBattleUIRegression/index.json`. 로그: `Saved/NativeBattleUI/Build.log`, `VisualFinal.log`, `Regression.log`.

검증 결과는 `Saved/NativeBattleUI` 및 `Saved/Automation/NativeBattleUI*`에 보관한다. C++ 빌드, 테스트용 월드의 거래/집계 검사, 네이티브 Slate 패널 렌더링과 실제 메인맵 Play 검증은 서로 구분한다. `Native*.png`는 테스트용 데이터로 그린 실제 C++ 패널이며 게임 맵을 촬영한 화면은 아니다.

실제 Play 확인 항목: 아군/적 클릭 후 스킬·장비 호버, 빈 바닥/X/Esc 닫기, 상점 구매·새로고침·잠금, 보상 선택, 아군 드래그 → 가격 확인 → 즉시 판매/장비 반환, 전투 중 보드 판매 금지·대기석 판매 허용, 라운드 종료 기록 보존과 다음 전투 초기화, 다른 해상도에서 기존 HUD와 겹침 여부.
