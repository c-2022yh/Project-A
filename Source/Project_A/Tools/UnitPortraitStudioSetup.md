# 유닛 초상화 촬영 도구

## 기사 한 장 촬영

1. 별도 빈 레벨을 열고 Place Actors / 액터 배치에서 `Unit Portrait Studio`를 찾아 배치한다.
2. Portrait → Unit → Unit Row의 Data Table을 `DT_Units`, Row Name을 `Knight`로 지정한다.
3. Portrait → Actions → Refresh Preview를 누른다. DT의 몸체·양손 무기·소켓·외형 보정을 그대로 읽는다.
4. Open Preview로 렌더 타깃을 열어 구도를 확인한다.
5. Camera Distance / Yaw / Elevation / Field Of View / Focus Height / Aim Offset을 조절한다.
   기본 구도는 모델 정면(+Y)에서 가슴 위를 바라보는 설정이다.
6. Pose Animation을 지정하면 Pose Seconds의 해당 프레임을 고정한다.
   비우면 DT의 Idle Animation을 사용하고, 그것도 없으면 기준 포즈를 사용한다.
7. Export PNG를 누른다. 기본 출력은 프로젝트 `Saved/UnitPortraits/T_Knight.png`, 1024×1024 투명 PNG다.
8. 결과를 확인해 Content/UI/Portraits 등에 임포트한 뒤 DT_Units → UI → Portrait에 직접 지정한다.

기본적으로 기존 파일을 덮어쓰지 않고 _001, _002 번호를 붙인다. 덮어쓰기가 필요하면
Overwrite Existing을 켠다. 오류는 Last Error, 저장 결과는 Last Export Path에서 확인한다.
촬영은 게임의 상점/전투 유닛을 생성하지 않고 별도 컴포넌트만 사용한다.
DT와 머티리얼 원본을 수정하지 않는다. 도구 액터는 에디터 전용으로 게임 빌드에서 제외한다.

## 일괄 촬영

기사로 구도와 조명을 확인한 후 Batch Rows에 필요한 행 이름들을 입력하고 Export Batch를 누른다.
같은 Data Table과 구도·조명·포즈 설정을 적용한다. 유닛 크기와 무기 길이가 다르므로
개별 결과에서 잘림을 확인한다. 포즈를 공유하려면 서로 호환되는 스켈레톤이어야 한다.
처리 결과는 Batch Results에 기록되고 선택했던 유닛 행은 복구된다.

## 촬영 방식

유닛 컴포넌트만 보이는 Scene Capture를 사용한다. 조명은 별도 lighting channel 1의
키/필/림 조명이고 Sky Lighting은 캡처에서 제외한다. 최종 색상과 inverse opacity를
각각 촬영해 PNG 알파를 합친다. 외부 그림자와 포스트프로세스의 영향을 줄이려면
전투 맵 대신 전용 빈 레벨에서 촬영한다.
첫 촬영은 메시·재질 컴파일 완료를 기다릴 수 있다.
NullRHI 자동 검사는 모델/무기/설정 연결만 검증한다. 실제 PNG 촬영에는 렌더링이 필요하다.
