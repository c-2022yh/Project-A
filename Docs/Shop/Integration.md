# 상점·성장 시스템 구조 및 연동

## 1. 시스템 개요

상점·성장 시스템은 플레이어의 기물 구매, 판매, 합성, 아이템 관리, 보상 획득을 담당한다.

각 Manager는 자신이 소유한 데이터와 관련된 규칙을 관리하며, 여러 Manager의 상태를 함께 변경해야 하는 작업은 `ShopTransactionManager`가 조율한다.

### 클래스 구성

| 클래스 | 주요 책임 |
|---|---|
| `AShopManager` | 골드, 상품 목록, 구매 가격, 리롤, 잠금, 보상 후보 |
| `ARosterManager` | 보유 기물, 기물 ID, 성급, 합성 규칙 |
| `UBenchManager` | 대기석 7칸의 논리적 점유 상태 및 대기석 내부 이동 |
| `AItemManager` | 아이템 정의, 미장착 아이템 보관함, 드롭, 장비 변경 규칙 |
| `AShopTransactionManager` | 여러 Manager에 걸친 작업의 조율 및 일관성 보장 |
| `UShopPanel` | 상점·아이템 UI 표시 및 사용자 요청 전달 |

시스템의 기본 원칙은 다음과 같다.

- 각 Manager는 자신의 상태와 규칙을 관리한다.
- 다른 Manager의 정보를 직접 변경하지 않고 해당 Manager의 기능을 사용한다.
- TransactionManager는 여러 Manager의 작업을 하나의 거래로 처리한다.
- 게임 진행 상태는 GameMode가 관리한다.
- 구매와 보드 배치는 별도의 기능으로 구분한다.
- 구매한 기물은 대기석으로 들어간다.

---

## 2. ShopManager

`AShopManager`는 상점의 경제 상태와 상품 목록을 관리한다.

### 소유 데이터

- `Gold`: 현재 골드
- `Catalog`: 판매 가능한 기물 정의
- `Offers`: 현재 상점에 표시된 상품
- `ShopOdds`: 라운드별 상품 등장 확률
- `bShopLocked`: 상점 잠금 여부
- `Rewards`: 현재 보상 선택지
- `RewardPool`: 보상 후보 목록
- 판매 환급 비율 및 처치 골드 설정

### 주요 조회 API

```cpp
int32 GetGold() const;
bool IsShopLocked() const;

int32 GetShopRevision() const;
TArray<FShopOffer> GetOffers() const;

int32 GetRewardRevision() const;
TArray<FRewardOffer> GetRewards() const;

FShopOffer GetOfferDefinition(FName UnitId) const;
```

### 담당 기능

**상품 관리**
- 카탈로그에서 상품 추첨
- 라운드별 확률 적용
- 상점 리롤
- 상점 잠금 및 유지

**골드 관리**
- 구매 비용 차감
- 기물 판매 금액 지급
- 라운드 골드 지급
- 처치 골드 지급

**보상 관리**
- 보상 후보 추첨
- 보상 선택지 관리
- 보상 선택 완료 처리

상점은 게임 전체의 Phase와 Round를 별도로 소유하지 않는다. 필요한 진행 정보는 GameMode를 통해 얻는다.

---

## 3. RosterManager

`ARosterManager`는 플레이어가 소유한 기물과 성장 상태를 관리한다.

### 기물 데이터

```cpp
struct FRosterUnit
{
    FGuid Id;
    FName UnitId;
    int32 Stars;
    int32 BaseCost;
};
```

| 필드 | 설명 |
|---|---|
| `Id` | 기물 인스턴스의 고유 ID |
| `UnitId` | 기물 종류 |
| `Stars` | 현재 성급 |
| `BaseCost` | 구매 가격을 기준으로 한 판매 계산용 값 |

같은 종류의 기물을 여러 개 보유할 수 있으므로 `UnitId`와 별도로 `FGuid`를 사용한다.

### 주요 조회 API

```cpp
TArray<FRosterUnit> GetUnits() const;

bool GetUnit(FGuid Id, FRosterUnit& Unit) const;

FUnitPosition GetPosition(FGuid Id) const;

FGuid FindOccupant(FUnitPosition Position) const;

bool GetProfile(FGuid Id, FRosterUnitProfile& Profile) const;

bool GetUnitEquipment(
    FGuid Id,
    TArray<FName>& Equipment
) const;

UBenchManager* GetBench() const;
```

### 합성 규칙

동일한 종류의 1성 기물 3개가 모이면 2성 기물 하나로 합성한다.

합성에 필요한 재료 선정과 결과 계산은 RosterManager가 담당한다.

주요 내부 함수는 다음과 같다.

```cpp
PlanAdmission(...)
PlanMerge(...)
PlanPendingMerges(...)
```

합성 과정에서 기존 기물 중 하나를 유지하고 나머지 재료를 제거한다.

보드에 배치된 기물이 재료에 포함된 경우에는 보드 기물을 우선 보존한다.

준비 단계에는 구매와 동시에 합성을 진행할 수 있다. 전투 중 구매한 기물의 합성은 다음 준비 단계에서 처리한다.

### 배치 시스템과의 연결

RosterManager는 `IUnitPlacement` 인터페이스를 통해 기물의 실제 위치와 액터 상태를 조회한다.

- 대기석 위치는 `BenchManager`에서 조회한다.
- 보드 위치는 `IUnitPlacement`에서 조회한다.
- 보유 기물의 등록·삭제·성급 변경은 RosterManager가 관리한다.
- 실제 전투 액터와 보드 위치 변경은 배치 시스템에서 처리한다.

---

## 4. BenchManager

`UBenchManager`는 `ARosterManager`가 소유하는 ActorComponent다.

대기석은 총 7칸으로 구성되며, 각 슬롯의 점유 상태는 기물의 `FGuid`로 관리한다.

### 소유 데이터

```cpp
TArray<FGuid> Slots;
```

배열의 각 원소는 대기석 슬롯 하나를 나타낸다.

유효하지 않은 GUID는 빈 슬롯을 의미한다.

### 주요 API

```cpp
int32 GetSlotCount() const;

FGuid GetOccupant(int32 Slot) const;

FUnitPosition FindFreeSlot() const;

FUnitPosition FindPosition(FGuid UnitId) const;

ETransactionResult RequestMove(
    FGuid UnitId,
    int32 Slot
);
```

### 담당 기능

- 대기석 점유 상태 조회
- 빈 대기석 탐색
- 기물의 대기석 위치 조회
- 대기석 내부 이동 및 교환
- 기물 추가·삭제에 따른 점유 갱신

대기석 내부 이동은 `RequestMove()`를 통해 처리한다.

보드와 대기석 사이의 이동은 배치 시스템이 담당하며, BenchManager의 점유 변경과 실제 유닛 액터의 이동이 함께 반영되도록 구성한다.

### 구매 시 사용

구매 요청이 발생하면 TransactionManager는 `FindFreeSlot()`을 통해 입고 위치를 얻는다.

일반 구매에서는 빈 대기석이 필요하다.

단, 구매 즉시 합성이 완성되는 경우에는 새로운 기물이 대기석을 점유하지 않고 합성 재료로 소비될 수 있다.

---

## 5. ItemManager

`AItemManager`는 아이템 정의와 미장착 아이템 보관함을 관리한다.

### 소유 데이터

```cpp
TArray<FName> Inventory;
```

각 원소는 아이템 정의를 식별하는 ID다.

### 주요 조회 API

```cpp
TArray<FName> GetInventory() const;

bool GetItem(
    FName Id,
    FItemDefinition& Item
) const;
```

### 아이템 정의

`FItemDefinition`은 데이터 테이블을 통해 제공된다.

```cpp
struct FItemDefinition
{
    FText Label;
    FText Description;
    FItemBonuses Bonuses;
    bool bCanDropOnKill;
};
```

아이템의 능력치 효과는 `FItemBonuses`에 정의한다.

```cpp
struct FItemBonuses
{
    float HP;
    float AttackDamage;
    float AbilityPower;
    float Armor;
    float AttackSpeed;
};
```

### 담당 기능

- 아이템 정의 조회
- 미장착 아이템 보관
- 아이템 지급
- 처치 시 아이템 드롭
- 장착 및 해제 시 보관함 변경 계획 수립
- 합성 과정에서 계승할 장비 개수 제한

### 장착 아이템의 소유권

아이템 상태는 다음과 같이 구분한다.

**미장착 아이템**
- ItemManager의 Inventory에서 관리한다.

**장착 아이템**
- 실제 전투 Unit이 소유한다.
- Unit이 장착된 아이템과 성급 등의 효과를 반영하여 최종 스탯을 계산한다.

아이템의 정의와 효과 데이터는 ItemManager가 제공한다.

기물 판매 시 장착 아이템은 보관함으로 반환한다.

합성 시 재료가 보유한 장비를 계승하며, 최대 장착 개수를 초과하는 아이템은 보관함으로 반환한다.

---

## 6. ShopTransactionManager

`AShopTransactionManager`는 여러 Manager의 상태를 함께 변경해야 하는 요청을 처리한다.

각 Manager가 제공하는 검증과 변경 기능을 조합하여 거래를 실행한다.

### 참조 객체

```cpp
AShopManager* Shop;
ARosterManager* Roster;
AItemManager* Items;
```

BenchManager는 `Roster->GetBench()`를 통해 접근한다.

### 공개 API

```cpp
bool EnterPreparation();

ETransactionResult GrantStartingUnit(
    FName UnitId
);

bool OpenRewards();

bool GrantKillReward(
    FGuid DefeatedEnemyId
);

ETransactionResult RequestBuy(
    int32 Slot,
    int32 OfferRevision
);

ETransactionResult RequestSell(
    FGuid UnitId
);

ETransactionResult RequestReward(
    int32 Slot,
    int32 SelectionRevision
);

ETransactionResult RequestReroll();

ETransactionResult RequestShopLock(
    bool bLocked
);

bool GrantRoundGold(
    int32 Amount
);

ETransactionResult RequestEquip(
    FGuid UnitId,
    FName ItemId
);

ETransactionResult RequestUnequip(
    FGuid UnitId,
    int32 Slot
);

bool IsConfigured() const;

FShopMatchState GetMatchState() const;
```

### 트랜잭션 처리 구조

여러 데이터가 변경되는 작업은 다음 순서로 처리한다.

1. 작업에 필요한 현재 상태를 조회한다.
2. 관련 Manager가 변경 가능 여부와 변경 내용을 판단한다.
3. 변경 내용을 하나의 작업 단위로 구성한다.
4. 실제 유닛과 배치 상태에 변경을 적용한다.
5. 성공하면 Roster와 Inventory 등의 상태 변경을 확정한다.
6. 거래 결과를 반환하고 변경 이벤트를 발생시킨다.

변경 적용에 실패한 경우에는 거래 전체를 실패 처리한다.

상품 비용이나 합성 재료를 TransactionManager가 직접 결정하지 않고, 해당 데이터를 관리하는 Manager의 기능을 사용한다.

---

## 7. 주요 기능별 처리 흐름

### 7.1 유닛 구매

```text
ShopPanel
    │ RequestBuy()
    ▼
ShopTransactionManager
    │
    ├─ ShopManager
    │   └─ 상품 및 골드 검증
    │
    ├─ BenchManager
    │   └─ 빈 슬롯 조회
    │
    ├─ RosterManager
    │   └─ 기물 추가 / 합성 계획
    │
    └─ BenchManager.ApplyChanges()
        └─ IUnitPlacement.ApplyUnitChanges()
    │
    ▼
기물 및 대기석 상태 확정
    │
    ▼
ShopManager에서 골드 차감 및 상품 소진
```

구매한 유닛은 대기석으로 들어간다.

구매 즉시 합성이 이루어지는 경우에는 RosterManager의 합성 계획에 따라 재료와 결과 기물을 반영한다.

구매 기능에서 직접 보드 배치를 수행하지 않는다.

### 7.2 기물 판매

```text
ShopPanel
    │ RequestSell(UnitId)
    ▼
ShopTransactionManager
    │
    ├─ RosterManager
    │   └─ 기물 및 위치 조회
    │
    ├─ Unit / Placement
    │   └─ 장착 아이템 조회
    │
    ├─ ItemManager
    │   └─ 반환할 아이템 계산
    │
    ├─ 배치 시스템
    │   └─ 기물 제거 반영
    │
    └─ ShopManager
        └─ 판매 골드 지급
```

판매 완료 시 기물은 보유 목록과 배치 위치에서 제거되고, 장착 아이템은 보관함으로 반환된다.

### 7.3 기물 합성

```text
RosterManager
    │
    ├─ 동일 종류의 1성 기물 탐색
    ├─ 합성 재료 결정
    ├─ 보존할 기물 결정
    └─ 2성 기물 변경 계획 생성
    │
    ▼
ShopTransactionManager
    │
    ├─ 장비 계승 내용 구성
    ├─ 장비 개수 제한 반영
    └─ 변경 내용 일괄 적용
    │
    ▼
2성 기물 유지 / 재료 제거
```

합성 규칙은 RosterManager가 담당하고, 장비 계승을 포함한 여러 시스템의 상태 변경은 TransactionManager가 조율한다.

### 7.4 아이템 장착 및 해제

```text
ShopPanel
    │ RequestEquip / RequestUnequip
    ▼
ShopTransactionManager
    │
    ├─ RosterManager
    │   └─ 대상 기물과 장비 조회
    │
    ├─ ItemManager
    │   └─ 보관함 및 장착 변경 검증
    │
    └─ IUnitPlacement
        └─ 실제 Unit 장비 변경 적용
    │
    ▼
아이템 보관함 확정
```

현재 장착 및 해제 요청은 보드에 배치된 기물을 대상으로 처리한다.

장착된 아이템에 따른 스탯 변화는 전투 Unit에서 계산한다.

### 7.5 보상 획득

```text
GameMode
    │ 보상 선택 단계
    ▼
ShopTransactionManager.OpenRewards()
    │
    ▼
ShopManager
    └─ 보상 후보 4개 생성
    │
    ▼
ShopPanel
    └─ 보상 선택
    │
    ▼
ShopTransactionManager.RequestReward()
    │
    ├─ 유닛 보상 → RosterManager / BenchManager
    │
    └─ 아이템 보상 → ItemManager
    │
    ▼
OnRewardReceived
```

유닛 보상은 대기석에 입고한다.

아이템 보상은 미장착 아이템 보관함에 추가한다.

---

## 8. 게임 진행 시스템 연동

게임 진행 상태는 GameMode가 관리한다.

상점·성장 시스템은 `IShopMatchProgress` 인터페이스를 통해 진행 상태를 조회한다.

### 진행 상태 조회

```cpp
FShopMatchState GetShopMatchState() const;
```

```cpp
struct FShopMatchState
{
    EShopPhase Phase;
    int32 Round;
    int32 DeploymentLimit;
};
```

### Phase 종류

| Phase | 의미 |
|---|---|
| `Inactive` | 게임 시작 전 |
| `Preparation` | 준비 단계 |
| `Combat` | 전투 단계 |
| `Settlement` | 정산 단계 |
| `RewardSelection` | 보상 선택 단계 |
| `Finished` | 게임 종료 |

`FShopMatchState`는 상점 시스템에서 사용하는 진행 상태의 표현이며, 실제 진행 상태의 소유자는 GameMode다.

### 단계별 호출

**게임 시작**
- ShopManager, RosterManager, ItemManager, TransactionManager 구성
- 초기 기물 지급 시 `GrantStartingUnit()` 호출

**준비 단계**
- GameMode에서 준비 상태 설정
- `EnterPreparation()` 호출
- 상품 생성 및 갱신
- 대기 중인 합성 처리

**전투 단계**
- GameMode에서 전투 진행
- 적 처치 시 `GrantKillReward()` 호출

**정산 단계**
- `GrantRoundGold()` 호출

**보상 선택 단계**
- `OpenRewards()` 호출
- 유저가 보상을 선택하면 `RequestReward()` 호출
- `OnRewardReceived` 이벤트로 보상 획득 완료 알림

**다음 라운드**
- GameMode에서 라운드 및 출전 인원 제한 갱신
- 준비 상태로 전환
- `EnterPreparation()` 호출

### 거래 가능 단계

`FShopMatchState`에서 다음 함수를 제공한다.

```cpp
bool CanTrade() const;
bool CanManageBoard() const;
```

- 거래는 준비 및 전투 단계에서 가능하다.
- 보드 관련 관리는 준비 및 보상 선택 단계에서 가능하다.

TransactionManager는 현재 게임 상태에 따라 요청을 처리한다.

---

## 9. 보드·전투 시스템 연동

RosterManager는 `IUnitPlacement` 인터페이스를 통해 실제 유닛 액터와 보드 배치 시스템에 접근한다.

### 인터페이스

```cpp
FUnitPosition GetUnitPosition(FGuid Id) const;

FGuid GetOccupant(FUnitPosition Position) const;

bool GetUnitEquipment(
    FGuid Id,
    TArray<FName>& Equipment
) const;

bool GetUnitProfile(
    FGuid Id,
    FRosterUnitProfile& Profile
) const;

FGuid GetHoveredUnit() const;

bool ApplyUnitChanges(
    const TArray<FRosterUnitChange>& Changes,
    EShopPhase Phase,
    int32 DeploymentLimit
);
```

### 주요 데이터

**FUnitPosition**

```cpp
struct FUnitPosition
{
    EUnitLocation Location;
    int32 Row;
    int32 Column;
};
```

- `Bench`: Column을 대기석 슬롯 인덱스로 사용한다.
- `Board`: Row와 Column을 보드 좌표로 사용한다.
- `None`: 배치되지 않은 상태다.

**FRosterUnitChange**

기물 추가, 제거, 변경, 이동을 표현한다.

```cpp
enum class ERosterUnitEdit
{
    Add,
    Remove,
    Update,
    Move
};
```

변경 데이터에는 기물 정보, 목적지, 장비 변경 내용, 성급에 따른 능력치·외형 배율이 포함된다.

### 배치 시스템의 역할

- 실제 기물 액터 생성 및 제거
- 보드와 대기석 사이의 유닛 이동
- 보드 배치 가능 여부 검증
- 출전 인원 제한 적용
- 유닛 교환
- 장비 및 성급 변경을 실제 Unit에 반영
- 유닛 프로필 제공

대기석의 논리적 점유 상태는 BenchManager가 관리하며, 실제 액터와 타일의 점유 상태는 배치 시스템이 관리한다.

두 상태는 기물의 GUID를 기준으로 연결한다.

### 전투 Unit의 역할

실제 전투 Unit은 자신의 전투 관련 상태를 관리한다.

- 기본 스탯
- 최종 스탯
- 성급에 따른 효과
- 장착 아이템
- 아이템 및 성장 효과에 따른 스탯 재계산
- 체력과 전투 행동

ItemManager는 아이템의 정의 및 미장착 보관함을 관리하고, 전투 Unit은 장착 상태와 효과 적용을 담당한다.

---

## 10. ShopPanel

`UShopPanel`은 `UWorldSubsystem`으로 구현된 상점 UI다.

상점 시스템의 조회 API를 통해 화면을 구성하고, 사용자 입력을 적절한 요청 함수로 전달한다.

### 표시 정보

- 현재 골드
- 상점 상품 5개
- 리롤 및 잠금 상태
- 보유 아이템
- 선택한 기물의 정보
- 장착 아이템
- 보상 선택지

### 호출 관계

```text
ShopPanel
    │
    ├─ ShopManager
    │   └─ 상품, 골드, 보상 정보 조회
    │
    ├─ RosterManager
    │   └─ 기물 및 장비 정보 조회
    │
    ├─ ItemManager
    │   └─ 아이템 정보 조회
    │
    └─ ShopTransactionManager
        └─ 구매 / 판매 / 리롤 / 장착 / 보상 요청
```

UI는 거래 결과를 표시하지만, 기물이나 아이템의 상태를 직접 변경하지 않는다.

---

## 11. 초기 설정

### 상점

`BP_ShopManager`에서 다음 데이터를 설정한다.

- `Catalog`: 판매 기물 ID, 이름, 비용
- `ShopOdds`: 라운드별 등장 확률
- `StartingGold`: 시작 골드
- `KillGold`: 처치 골드
- `BonusKillGold`: 추가 처치 골드
- `BonusKillGoldChance`: 추가 골드 확률
- `OneStarRefundRate`: 1성 판매 환급 비율
- `TwoStarRefundRate`: 2성 판매 환급 비율
- `RewardPool`: 보상 후보

### 아이템

`BP_ItemManager`에서 다음 데이터를 설정한다.

- `ItemDefinitions`: 아이템 데이터 테이블
- `KillItemChance`: 처치 시 아이템 드롭 확률

### 기물

`BP_RosterManager`에서 다음 데이터를 설정한다.

- `Placement`: 보드·전투 연동 객체
- `TwoStarStatMultiplier`: 2성 스탯 배율
- `TwoStarVisualScale`: 2성 외형 배율

### TransactionManager

`BP_ShopTransactionManager`에 다음 객체를 연결한다.

```text
Shop   → BP_ShopManager
Roster → BP_RosterManager
Items  → BP_ItemManager
```

BenchManager는 RosterManager에 포함되어 있으므로 별도로 생성하지 않는다.

---

## 12. 테스트

상점·성장 시스템의 자동 테스트는 다음 이름으로 등록되어 있다.

```text
ProjectA.Shop.Transactions
```

테스트에서는 GameMode와 `IUnitPlacement`의 테스트 구현을 통해 거래를 검증한다.

주요 검증 항목은 다음과 같다.

- 구매 성공 및 골드 차감
- 구매한 기물의 대기석 입고
- 빈자리 부족 시 구매 거절
- 구매 실패 시 기존 상태 유지
- 전투 중 구매와 합성 보류
- 준비 단계에서 기물 합성
- 합성에 따른 장비 계승
- 판매와 아이템 반환
- 장착 및 해제
- 리롤 및 잠금
- 처치 골드 및 아이템 드롭
- 보상 선택
- 대기석 내부 교환

### 상점 테스트맵

```text
/Game/ShopTests/ShopTest
```

테스트맵에서는 상점 구매와 대기석의 기물 표시, 이동, 아이템 UI 등을 확인할 수 있다.

---

## 13. 전체 구조 요약

```text
                 GameMode
                    │
             게임 진행 상태
                    │
                    ▼
             ShopTransactionManager
                    │
         ┌──────────┼──────────┐
         │          │          │
         ▼          ▼          ▼
    ShopManager RosterManager ItemManager
                    │
                    ▼
               BenchManager
                    │
                    ▼
              IUnitPlacement
                    │
           ┌────────┴────────┐
           ▼                 ▼
      BoardManager        BattleUnit
```

이 구조에서 각 객체의 핵심 책임은 다음과 같다.

- **GameMode:** 게임 진행을 결정한다.
- **ShopManager:** 경제와 상점 상품을 관리한다.
- **RosterManager:** 보유 기물과 합성을 관리한다.
- **BenchManager:** 대기석의 논리적 점유 상태를 관리한다.
- **ItemManager:** 아이템 정의와 미장착 보관함을 관리한다.
- **BattleUnit:** 장착 아이템과 전투 스탯을 관리한다.
- **BoardManager:** 실제 보드 및 유닛 배치를 관리한다.
- **ShopTransactionManager:** 여러 시스템에 걸친 거래를 조율한다.
- **ShopPanel:** 상태를 표시하고 사용자 요청을 전달한다.

**상점은 기물을 구매하고, 대기석은 구매한 기물을 수용하며, 보드는 기물 배치를 관리한다. TransactionManager는 이 과정에서 여러 객체의 상태 변경이 하나의 거래로 처리되도록 조율한다.**

## 14. 통합 DT 표시 이름·보상·상점 확률

- `DT_Units > Display Name`: 상점, 지정 유닛 보상, 유닛 정보창의 표시 이름. 비어 있으면 RowName을 사용한다. RowName은 기존 참조를 위해 유지한다.
- 유닛 Actor의 BP에서는 `Get Display Name`으로 같은 이름을 조회할 수 있다.
- `DT_Rounds > Reward Pool > Kind = Unit`: 기존 지정 유닛 보상. `Definition Id`에 DT_Units의 RowName, `Stars`에 1 또는 2를 입력한다.
- `Kind = Random Unit`: `Definition Id`는 None, `Stars`는 1 또는 2, `Unit Cost`는 1~5를 입력한다. 현재 상점 카탈로그의 해당 코스트 유닛 중 균등 추첨한다.
- 랜덤 카드는 종류 대신 코스트와 성급을 표시한다. 실제 유닛은 카드 생성 때 결정되며, 벤치 부족 등으로 수령을 재시도해도 바뀌지 않는다.
- `Kind = Item`: `Definition Id`는 DT_Items의 RowName. `Kind = Gold`: `Gold Amount`는 양수. 두 종류는 유닛의 성급/코스트를 사용하지 않는다.
- `Kind = Random Item`: `Definition Id`는 None. DT_Items의 전체 유효 행 중 하나를 균등 추첨한다. `Can Drop on Kill`은 이 보상을 제한하지 않는다. 카드에는 실제 아이템 이름/아이콘을 숨기고 `랜덤 아이템`으로 표시한다. 결과는 카드 생성 시 고정하며 수령 시 보관함에 1개 지급한다.
- 랜덤 유닛 카드 표시는 `랜덤 n코스트 n성 유닛`이다. 랜덤 아이템의 Stars/Unit Cost/Gold Amount는 사용하지 않는다. 같은 라운드에서 Random Item 후보를 여러 개 복제하지 말고 Weight로 등장 가중치를 조절한다.
- `Weight`는 카드 추첨의 상대 가중치이며 0은 제외한다. 각 라운드는 기존처럼 유효하고 서로 다른 후보가 최소 4개 필요하다. 랜덤 후보는 코스트와 성급 조합으로 구분한다.
- `Shop Cost Weights`: 5개 원소를 1~5코스트 순서로 입력한다. 예: `[70,25,5,0,0]`. 합이 100일 필요는 없으며 0은 해당 코스트 제외다. 실제 후보가 없는 코스트는 추첨에서 빠지고 남은 가중치로 정규화된다.
- 확률 배열을 비워두면 기존 ShopOdds를 사용한다. 배열을 입력한다면 5개 모두 유한한 0 이상의 값이어야 하며, 실제 후보가 있는 코스트에 양수 가중치가 필요하다.
- 확률은 라운드 시작의 새 상품과 리롤에 적용한다. 잠긴 상품은 유지하고 잠금 해제 후 리롤부터 현재 라운드 확률을 사용한다. 구매 가격과 리롤 비용은 바꾸지 않는다.
- 첫 상점의 구매 가능한 기물 보장도 지정한 코스트 범위 안에서만 동작한다. 시작 골드로 살 수 있는 코스트를 하나 이상 허용해야 한다.

위 필드는 C++ 구조체 변경을 포함한다. 에디터 종료 후 일반 Development Editor 빌드와 재실행으로 반영한다. 코드/문서 연결만 확인한 상태이며 컴파일·자동 테스트·PIE 확인은 별도다.

## 15. 2성 합성 연출 BP 연결

공통 유닛 BP `/Game/BluePrints/Units/UnitBase/BP_UnitBase`의 Event Graph에 `Event Unit Merged`를 추가한다. 실제 메인맵의 `Main Map Unit Class`가 이 BP 또는 이 이벤트를 상속하는 자식인지 확인한다.

- `Self`: 합성이 끝난 2성 유닛. 이벤트 시점에는 로스터, 장비/성장 계승, 구매 골드/상품 또는 보상 수령 처리가 확정되어 있다.
- `Material Locations`: 제거된 재료 유닛의 월드 위치 배열. 결과 유닛 자신의 위치는 제외한다. 제거된 Actor를 다시 찾지 말고 이 좌표를 사용한다.
- `Unspawned Material Count`: 구매/보상으로 즉시 소비되어 외형 위치도 없는 재료 개수. 빈 벤치에 등장 외형을 표시하는 합성은 0, 벤치가 가득 찬 즉시 합성은 1, 이미 배치된 3개 합성은 0이다. 위치가 없는 재료의 빛은 결과 위치에서 표시하거나 생략한다.

첫 연결은 `Event Unit Merged → Spawn System at Location → Play Sound at Location`으로 한다. 두 노드의 위치는 `Self → Get Actor Location`에 높이 오프셋을 더해 연결한다. 시스템과 사운드는 실제 선택한 에셋을 지정한다. 아직 BP/에셋을 연결하지 않았다면 화면에는 아무 연출도 추가되지 않는다.

확장할 때는 별도 `BP_MergeEffect` Actor에 재료 위치 배열과 결과 위치를 전달하고, Timeline으로 빛 구체를 목표에 모은 뒤 섬광/별 두 개를 표시한다. Timeline은 연출 Actor에서 실행해 유닛의 이동·공격·스케일을 변경하지 않는다. 한 번 재생 후 연출 Actor를 정리한다.

실패한 거래와 합성 없는 구매, 처음부터 2성인 보상에는 이벤트를 보내지 않는다. 전투 중 구매로 모인 재료는 기존처럼 다음 준비 단계의 실제 합성 때 연출한다. 연출 BP에서 구매/장착/판매/합성을 다시 호출하지 않는다.

코드 연결만 완료했으며 BP 작성·이펙트/사운드 지정·컴파일·PIE 확인은 별도다. 확인 항목은 보드/벤치 즉시 합성, 준비 단계의 여러 합성, 합성 실패 시 미재생, 장비/스킬 성장 계승 유지다.

### 사라지는 1성 재료의 사망 모션·페이드

- 합성 전에 재료의 몸체·양손 무기·머티리얼·소켓·월드 Transform·DT Death Montage를 기록한다. 게임 거래가 성공한 뒤 `MergeMaterialVisual` 외형 Actor를 생성한다. 실패한 거래에는 생성하지 않는다.
- 로스터/타일 점유/장비 계승/재료 제거는 기존처럼 즉시 처리한다. 연출 Actor에는 충돌, 선택, 체력바, 전투 AI, 유닛 AnimBP가 없다. 본체와 다른 동적 머티리얼을 사용한다.
- 재료 유닛의 `DT_Units > Animations > Death Montage`를 연출 전용 복제본에서 최대 0.3초로 압축 재생하고 마지막 최대 0.2초 동안 페이드한다. 실제 유닛/DT 모션 속도는 유지한다. 모션이 없으면 페이드만 한다.
- 복제본에 복사된 머티리얼이 이미 MID여도 `CreateDynamicMaterialInstance`로 재사용하지 않는다. 정적 부모에서 새로운 MID를 명시적으로 만들고 외형 파라미터를 복사한 뒤 페이드한다. 남아 있는 2성과 기존 유닛의 MID는 변경하지 않는다.
- 몸체와 무기 재질은 기존 사망 페이드와 동일하게 `UnitOpacity` Scalar Parameter가 실제 투명도/마스크에 연결되어 있어야 한다. Masked 재질은 `UnitOpacity(기본 1) → DitherTemporalAA → Opacity Mask`를 사용한다. 기존에 마스크/투명도가 있는 재질은 연결을 덮어쓰지 말고 기존 값과 결합한다. 파라미터가 없으면 로그에 `MERGE_MATERIAL_VISUAL` 경고를 남기고 해당 부분은 마지막에 즉시 제거된다.
- 별도 조절이 필요하면 C++ 클래스 `MergeMaterialVisual`에서 BP 자식을 만들고 `Death Montage Override`, `Fade Seconds`를 설정한 뒤, `BP_UnitBase > Class Defaults > Unit|Presentation > Merge Material Visual Class`에 지정한다. None이면 재료 외형 연출만 끈다.
- 실제로 사라지는 재료에만 적용한다. 남는 2성에는 적용하지 않는다. 빈 벤치가 있으면 구매로 즉시 소비된 세 번째 재료도 연출용 외형으로 표시한다. 벤치가 가득 차면 기존 재료 1개만 연출하며, 이미 존재하는 3개를 합성하면 제거되는 2개가 대상이다.
- 기존 `Event Unit Merged`와 빛/섬광/별은 계속 실행된다. 모션 길이와 기존 BP의 0.3초 지연은 독립적이므로 실제 화면에서 타이밍을 조절한다.
- 새 C++ 클래스와 BP 노출 프로퍼티가 추가되어 에디터 종료 후 일반 Development Editor 빌드·재실행이 필요하다. 코드 연결만 확인했으며 컴파일·PIE 검증은 수행하지 않았다.

### 빈 벤치가 있는 구매 즉시 합성의 등장 순서

- 구매 전 `FindFreeSlot` 결과가 비어 있는 실제 벤치를 가리킬 때만, 해당 위치와 같은 종류의 기존 1성 외형을 기록한다. 등장 외형도 게임 유닛이 아니며 실제 슬롯을 점유하지 않는다.
- 구매/합성/골드 처리는 즉시 확정한다. 거래 실패 시 외형과 지연 이벤트 모두 실행하지 않는다.
- 빈 칸의 새 외형은 DT의 Spawn Montage를 최대 0.2초로 압축 재생한다. 기존 재료 외형은 그동안 Idle Animation을 재생한다. 최대 0.2초 뒤 재료들의 사망 모션·페이드와 기존 `Event Unit Merged`를 시작한다. 등장과 사망 외형은 합쳐서 최대 약 0.5초이며, 해당 이벤트 이후의 빛/섬광/별 BP 연결은 유지한다.
- 등장 모션이 없거나 유효한 재생 시간이 없으면 대기하지 않는다. 빈 칸이 없거나 외형 기능을 끈 경우에도 기존 즉시 합성 연출을 유지한다.
- 새 외형 위치도 `Material Locations`에 포함한다. 빈 칸이 있는 즉시 합성은 기존 제거 재료 위치와 새 등장 위치에서 빛이 모여들며 `Unspawned Material Count`는 0이다.
- 결과 유닛이 판매/제거되거나 전투에 참여하면 외형을 정리하고 지연된 완성 이벤트를 생략한다. 이벤트는 라운드가 바뀌거나 준비/보상 단계가 끝난 경우에도 생략한다.
- 검증 항목: 빈 벤치 구매 합성(등장 후 합성), 가득 찬 벤치 구매 합성(즉시), 합성 없는 구매, 여러 종류 연속 합성, 등장 중 결과 판매/전투 시작, 거래 실패. 일반 빌드 후 실제 PIE 확인이 필요하다.
