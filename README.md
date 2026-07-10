# vxworks-ursim-controller

Ubuntu 위에서 돌아가는 URSim(Universal Robots 시뮬레이터)을 VxWorks 애플리케이션이
네트워크로 제어하는 프로젝트.

- 타깃: VxWorks 7, 개발/검증은 **VxWorks Simulator(vxsim)** 로 Ubuntu 호스트에서
  진행 (실장비 없이 같은 머신에서 컨트롤러 ↔ URSim을 붙여볼 수 있음)
- URSim: Ubuntu에 Docker로 띄운 공식 URSim 컨테이너
- 연결: UR 컨트롤러가 노출하는 세 가지 TCP 인터페이스를 사용
  - Dashboard Server (29999) — 전원/브레이크/프로그램 재생 등 상태 제어
  - Secondary Interface (30002) — URScript 전송(간단한 모션 명령 등)
  - RTDE (30004) — 관절 각도 등 실시간 상태 스트림 구독

현재 상태와 프로토콜 구현 범위는 [`docs/PROTOCOL.md`](docs/PROTOCOL.md),
VxWorks 빌드 방법은 [`docs/BUILD.md`](docs/BUILD.md), Ubuntu에서 URSim을 띄우고
네트워크를 잇는 방법은 [`docs/SETUP_UBUNTU.md`](docs/SETUP_UBUNTU.md),
전체 구조는 [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)를 참고.

## 저장소 구조

```
src/
  include/
    ur_dashboard.h      Dashboard Server(29999) 클라이언트
    ur_secondary.h      Secondary Interface(30002) 클라이언트 (URScript 전송)
    ur_rtde.h           RTDE(30004) 클라이언트 (실시간 상태 구독)
    ursim_controller.h  위 세 클라이언트를 묶는 컨트롤러 태스크
  ur_dashboard.c
  ur_secondary.c
  ur_rtde.c
  ursim_controller.c
  CMakeLists.txt        VxWorks VIP(VxWorks Image Project)에 포함시키기 위한 빌드 설정
docs/
  ARCHITECTURE.md       전체 구조 (VxWorks ↔ URSim, Ubuntu 네트워킹)
  PROTOCOL.md           사용하는 UR 인터페이스와 구현 범위/한계
  BUILD.md              VxWorks 7 SDK로 빌드하는 방법
  SETUP_UBUNTU.md       Ubuntu에서 URSim(Docker) 실행 + vxsim 네트워크 연결
  ROADMAP.md            다음 계획
scripts/
  docker-compose.yml    URSim 컨테이너 정의
  run_ursim.sh          URSim 기동 스크립트
```

## 빠른 요약

1. `scripts/run_ursim.sh` 로 Ubuntu에 URSim을 띄운다.
2. VxWorks(vxsim 또는 실제 타깃)에서 `ursimControllerStart("<URSim IP>")` 를
   커널 셸에서 호출하면:
   - Dashboard Server로 전원을 켜고 브레이크를 해제한 뒤 로봇이 `RUNNING` 상태가
     될 때까지 대기
   - Secondary Interface로 데모 `movej` URScript를 전송
   - RTDE로 `timestamp`, `actual_q`, `robot_mode` 를 구독해 주기적으로 로그 출력

이 저장소는 아직 실제 VxWorks 타깃/URSim 조합으로 end-to-end 검증되지 않았다.
실기 테스트 중 프로토콜이 문서와 어긋나는 부분이 있으면 이슈로 남겨서
`docs/PROTOCOL.md`를 갱신해 나갈 예정이다.
