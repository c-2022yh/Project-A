# AP 평타 전환 패시브

네이티브 부모 클래스: `BasicAttackAPConversionSkill`. 기본 공격 피해식을 `현재 AP × 성급별 계수`의 마법 피해로 대체한다. 기존 AD 평타에 추가 피해를 더하지 않는다. 공격력이 0이어도 AP와 계수가 양수이면 정상적으로 적중한다.

뇌전술사·원소술사 등 각 유닛용 BP를 만들어 기존 액티브와 함께 DT_Units → Skill Classes에 추가한다. 기존 액티브를 지우지 않는다. 서로 다른 BP를 사용하면 유닛별 계수를 독립적으로 조절할 수 있다.

BP 클래스 디폴트 → AP Attack:

- One Star AP Ratio: 1성 계수. 기본 0.5 = AP 50%.
- Two Star AP Ratio: 2성 계수. 기본 0.9 = AP 90%. 자동 1.8배는 추가로 곱하지 않는다.
- UI → Display Name / Description / Icon: 이름·설명·아이콘.

변환한 피해는 기존 평타 요청 하나로 적용한다. 근접·즉시·투사체 모두 지원하며 기존 모션·투사체·빔·소리·공격 속도·치명타·공격 측 피해 배율·평타 적중 마나 처리를 유지한다. 피해는 방어력 대신 마법 저항력과 보호막을 거친다. 발사 시점의 AP와 계수를 복사하므로 비행 중 AP가 바뀌어도 이미 발사한 탄에는 반영하지 않는다. 별도의 적중 이펙트나 추가 피해 이벤트는 생성하지 않는다.

기존 Basic Attack의 Attack Damage Ratio / Flat Damage는 이 패시브의 피해식으로 대체한다. 공통 평타 강화의 추가 배율·고정 피해는 변환 뒤 기존 정책대로 적용된다. 저격수·룬 검사처럼 평타 피해식을 바꾸는 다른 패시브와의 중복 장착은 피한다.

공격력은 자동으로 낮추지 않는다. DT_Units → Base Stats → Attack Damage에서 필요에 따라 조절한다. 이 유닛의 액티브나 다른 효과가 AD를 사용하는지도 함께 확인한다.

툴팁: `{DAMAGE:0}`, `{MAGIC_DAMAGE:0}`, `{AP_RATIO}%`, `{EFFECT0.VALUE}`, `{EFFECT0.AP_RATIO}%`는 현재 성급·AP를 반영한다. `{OneStarAPRatio:percent}`와 `{TwoStarAPRatio:percent}`로 두 원본 계수를 표시할 수도 있다. 기본 문구에는 색상 태그가 포함되어 있다. 표시는 방어·치명타 적용 전 값이다.
