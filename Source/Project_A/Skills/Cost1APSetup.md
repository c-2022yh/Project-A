# 기사 보호막·마법사 화염구 AP 전용 계산

기사 BP 클래스 디폴트 → Knight Shield:

- One Star Shield AP Ratio / Two Star Shield AP Ratio: 1성·2성 보호막 계수. `1.2` = AP 120%.

마법사 BP 클래스 디폴트 → Fireball → Damage:

- One Star Damage AP Ratio / Two Star Damage AP Ratio: 1성·2성 피해 계수. `1.8` = AP 180%.

효과값은 현재 AP에 해당 성급의 계수를 곱한다. 기본값·AD 계수·자동 성급 배율은 더하지 않는다. 기존 Settings → Effects의 Base Value / Two Star Base Value / Attack Damage Ratio / Ability Power Ratio는 이 두 스킬의 보호막·피해 계산에 사용하지 않는다. 지속시간·시전·투사체·범위·연출 설정은 기존 값을 유지한다. 화염구는 기존처럼 발사 때 계산한 값을 명중 시 적용한다.

기존 저장 BP는 AP 100일 때의 효과량을 유지하도록 계수를 이전한다. 마이그레이션 전 수치는 Saved/Cost1APBefore.json, 결과는 Saved/Cost1APMigration.json에 기록한다. DT 능력치는 변경하지 않는다.

`{SHIELD}`, `{DAMAGE}`, `{AP_RATIO}`, `{EFFECT0.VALUE}`, `{EFFECT0.AP_RATIO}`는 현재 성급·AP를 반영하며 `{BASE}`와 `{AD_RATIO}`는 0이다. 원본 계수도 `{OneStarShieldAPRatio:percent}`, `{TwoStarShieldAPRatio:percent}`, `{OneStarDamageAPRatio:percent}`, `{TwoStarDamageAPRatio:percent}`로 읽을 수 있다. 기존 색상 태그와 Description을 그대로 사용할 수 있다.
