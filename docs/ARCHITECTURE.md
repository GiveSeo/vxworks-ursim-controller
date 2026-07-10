# 구조

## 전체 그림

```
                        Ubuntu 호스트
        ┌─────────────────────────────────────────────┐
        │                                               │
        │   ┌───────────────────┐   TCP/IP    ┌───────┐ │
        │   │ VxWorks (vxsim)   │────────────▶│ URSim │ │
        │   │  ursim_controller │   29999      │Docker │ │
        │   │  - dashboard      │   30002      │Cont.  │ │
        │   │  - secondary      │   30004      │       │ │
        │   │  - rtde           │◀────────────│       │ │
        │   └───────────────────┘              └───────┘ │
        │                                               │
        └─────────────────────────────────────────────┘
```

개발/검증 단계에서는 실제 로봇 컨트롤러나 VxWorks 하드웨어 타깃 없이, Ubuntu
호스트 하나에서 전부 재현할 수 있게 구성한다.

- **URSim**: Universal Robots가 배포하는 공식 시뮬레이터를 Docker 컨테이너로
  Ubuntu에 띄운다 (`scripts/docker-compose.yml`). 실제 로봇 컨트롤러와 동일한
  Dashboard(29999)/Primary(30001)/Secondary(30002)/RTDE(30004) 인터페이스를
  그대로 노출하므로, 이 프로젝트의 클라이언트 코드는 실제 로봇에도 그대로
  붙는다.
- **VxWorks 애플리케이션**: VxWorks 7의 시뮬레이터 타깃인 **vxsim**으로 빌드해
  Ubuntu 호스트에서 사용자 프로세스로 실행한다. vxsim은 호스트 네트워크
  스택을 그대로 사용하므로 Docker 브리지 네트워크(`ursim-net`)를 통해 URSim
  컨테이너에 도달할 수 있다. 실제 타깃(예: BSP가 있는 보드)에서 빌드/실행할
  때는 타깃과 Ubuntu 호스트가 같은 LAN에 있으면 되고, 코드 변경은 필요 없다
  (연결 대상 IP만 바뀐다).

## 소프트웨어 구성

`ursim_controller` 태스크(진입점 `ursimControllerStart()`)가 세 개의 클라이언트
모듈을 묶는다.

| 모듈           | 대상 포트 | 역할 |
|----------------|-----------|------|
| `ur_dashboard` | 29999     | 전원 on/off, 브레이크 해제, 프로그램 load/play/stop, robotmode 조회 등 상태 제어. 줄 단위 텍스트 프로토콜이라 가장 먼저 붙여서 로봇을 "움직일 수 있는 상태"로 만드는 데 쓴다. |
| `ur_secondary` | 30002     | URScript 코드를 그대로 소켓에 써서 로봇이 실행하게 한다 (`movej`, `movel`, `textmsg` 등). 별도의 UR 프로그램(.urp)을 미리 만들 필요 없이 즉석 명령을 보낼 수 있다. |
| `ur_rtde`      | 30004     | 실시간 상태 구독. 프로토콜 버전 협상 → 출력 레시피 등록(`timestamp,actual_q,robot_mode`) → 스트림 시작 순으로 핸드셰이크한 뒤, 별도 태스크에서 계속 수신하며 콜백으로 상위에 전달한다. |

`ursim_controller.c`는 다음 순서로 동작한다.

1. Dashboard에 연결 → `power on` → `brake release` → `robotmode`가
   `RUNNING`이 될 때까지 폴링(타임아웃 있음).
2. RTDE에 연결해 위 레시피로 구독을 시작하고, 수신 전용 태스크
   (`ursimRtdeTask`)를 `taskSpawn`으로 띄워 주기적으로 관절 각도를 로그로
   출력한다.
3. Secondary Interface에 연결해 데모 `movej` 스크립트를 전송한다.

RTDE 수신 태스크와 메인 컨트롤 로직 사이의 상태 공유(마지막 수신 관절값 등)는
뮤텍스(`semMCreate`)로 보호한다.

## 왜 세 인터페이스를 나눠서 쓰는가

- Dashboard만으로는 로봇을 움직일 수 없다 (전원/프로그램 상태 제어 전용).
- Secondary/Primary로 URScript를 보내는 것만으로는 상태를 세밀하게 읽을 수
  없다 (응답이 로봇 상태 텍스트 스트림이라 파싱이 번거롭고, 주기가 낮음).
- RTDE는 상태 구독에는 좋지만, 실제로 궤적을 실시간으로 써 넣으려면(서보
  제어) 로봇 쪽에서 RTDE 입력을 읽는 URScript 프로그램이 먼저 돌고 있어야
  한다. 이 저장소의 1차 목표는 "감시 + 이산적인 모션 명령"이므로 RTDE는
  읽기 전용으로만 쓴다 (쓰기/서보 제어는 로드맵 참고).
