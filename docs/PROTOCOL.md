# 사용하는 UR 인터페이스

세 인터페이스 모두 URSim/실제 로봇 컨트롤러가 기본으로 열어 두는 TCP 포트를
그대로 쓴다. 별도 URCap이나 설정 변경 없이 URSim을 띄우면 바로 접속 가능하다.

## 1. Dashboard Server (TCP 29999)

줄 단위(`\n` 종료) ASCII 커맨드/응답 프로토콜. 연결하면 바로 명령을 보낼 수
있다.

`ur_dashboard.c`가 구현한 명령:

| 함수                          | 전송 커맨드            | 비고 |
|-------------------------------|-------------------------|------|
| `urDashboardPowerOn`          | `power on`               | |
| `urDashboardPowerOff`         | `power off`              | |
| `urDashboardBrakeRelease`     | `brake release`          | 팔이 초기화될 때까지 몇 초 걸림 |
| `urDashboardLoadProgram`      | `load <name>`            | `<name>`은 `.urp` 확장자 포함 |
| `urDashboardPlay`             | `play`                   | |
| `urDashboardStop`             | `stop`                   | |
| `urDashboardPause`            | `pause`                  | |
| `urDashboardCloseSafetyPopup` | `close safety popup`     | |
| `urDashboardUnlockProtectiveStop` | `unlock protective stop` | |
| `urDashboardGetRobotMode`     | `robotmode`               | 응답 예: `Robotmode: RUNNING` |
| `urDashboardIsRunning`        | `running`                 | 응답 예: `Program running: true` |

응답은 항상 한 줄이며, 성공/실패를 사람이 읽는 문자열로 돌려준다는 UR 특성상
`ur_dashboard.c`는 응답 문자열을 그대로 호출자에게 넘기고, `robotmode` /
`running`처럼 상태를 코드로 다뤄야 하는 것만 파싱한다.

**알려진 한계**: 로그인/세션 개념이 없고 한 번에 하나의 TCP 연결만 안정적으로
동작한다고 가정한다 (UR 권장 사항). 응답 타임아웃은 5초로 고정.

## 2. Secondary Interface (TCP 30002)

로봇 컨트롤러가 계속 상태를 밀어주는(push) 스트림이자, 동시에 클라이언트가
URScript 텍스트를 써 넣으면 그걸 프로그램으로 실행하는 양방향 채널이다. 이
프로젝트는 **쓰기 전용**으로만 쓴다 (상태 스트림 파싱은 RTDE로 대체).

`urSecondarySendScript()`는 URScript 소스를 그대로 소켓에 쓰고 개행으로
끝맺는다. 예:

```c
urSecondarySendScript(&h,
    "movej([0, -1.57, 0, -1.57, 0, 0], a=1.4, v=1.05)\n");
```

**알려진 한계**: 전송 후 실행 성공 여부를 이 인터페이스만으로는 알 수 없다
(비동기 push 스트림이라 실행 결과를 동기적으로 받지 않음). 실행 완료 확인은
RTDE로 `runtime_state` / `robot_mode` 를 구독해서 판단해야 하는데, 현재
레시피에는 포함돼 있지 않다 (로드맵 참고).

## 3. RTDE — Real-Time Data Exchange (TCP 30004)

바이너리 프로토콜, UR RTDE Protocol v2 기준. 메시지 헤더는 공통으로

```
uint16 size      (헤더 포함 전체 바이트 수, big-endian)
uint8  command
... payload ...
```

`ur_rtde.c`가 구현하는 핸드셰이크:

1. `REQUEST_PROTOCOL_VERSION` (`cmd = 'V' = 86`), payload: `uint16 version = 2`.
   응답 payload: `uint8 accepted`.
2. `CONTROL_PACKAGE_SETUP_OUTPUTS` (`cmd = 'O' = 79`), payload:
   `double frequency` + 콤마로 구분된 변수명 문자열(ASCII, 헤더 길이만큼).
   이 프로젝트가 구독하는 변수: `timestamp,actual_q,robot_mode`.
   응답 payload: 각 변수의 타입 문자열(콤마 구분) — 실패 시 타입 문자열 앞에
   `NOT_FOUND`가 붙는다.
3. `CONTROL_PACKAGE_START` (`cmd = 'S' = 83`), payload 없음. 응답 payload:
   `uint8 success`.
4. 이후 서버가 구독 주기마다 `DATA_PACKAGE` (`cmd = 'U' = 85`)를 계속 보낸다.
   payload: `uint8 recipe_id` + 등록한 변수 순서대로 패킹된 값
   (`timestamp`: `DOUBLE` 8바이트, `actual_q`: `VECTOR6D` = `double[6]` 48바이트,
   `robot_mode`: `INT32` 4바이트, 전부 big-endian).

`ur_rtde.c`는 이 고정 레시피(`timestamp,actual_q,robot_mode`)만 파싱하도록
하드코딩돼 있다 — 범용 RTDE 파서가 아니다.

**알려진 한계**:
- 레시피가 코드에 고정돼 있어 변수 목록을 바꾸려면 `UrRtdeState` 구조체와
  파싱 코드를 함께 고쳐야 한다.
- 쓰기(입력 레시피, `CONTROL_PACKAGE_SETUP_INPUTS` / 서보 제어용
  `speedj_target` 등)는 구현하지 않았다. 실시간 궤적 추종이 필요해지면 이
  부분을 추가해야 한다 (`docs/ROADMAP.md`).
- `GET_URCONTROL_VERSION` (`cmd = 'v' = 118`) 같은 부가 커맨드는 생략.

## 참고 자료

- Universal Robots RTDE Guide (컨트롤러 공식 문서, `RTDE Guide` PDF/온라인 문서)
- Universal Robots Client Interfaces (Dashboard/Primary/Secondary 명령 목록)

이 문서는 코드와 항상 같이 갱신한다. 실제 URSim/로봇과 붙여보다가 위 내용과
다르게 동작하는 부분을 발견하면 이슈로 남기고 여기를 고친다.
