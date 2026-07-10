# 다음 계획

- [ ] 실제 VxWorks(vxsim) + URSim 조합으로 end-to-end 검증, 프로토콜 문서와
      어긋나는 부분 수정
- [ ] RTDE 레시피를 설정 가능하게 만들기 (현재는
      `timestamp,actual_q,robot_mode` 로 고정)
- [ ] RTDE 입력(쓰기) 지원 — `CONTROL_PACKAGE_SETUP_INPUTS` 구현, 서보
      제어(`speedj`/`servoj` 목표값 스트리밍)를 위한 로봇 측 URScript
      상대 프로그램 준비
- [ ] Secondary Interface 전송 후 실행 결과를 RTDE `runtime_state` 로
      확인하는 동기화 로직 추가
- [ ] Dashboard 응답 파싱 강화 (현재는 `robotmode`/`running` 만 코드로 처리)
- [ ] VxWorks 커널 셸 커맨드 테이블에 등록해서 `ursimCmd power_on` 처럼 쓸 수
      있는 CLI 래퍼 추가
- [ ] 실제 로봇 컨트롤러(시뮬레이터가 아닌)로 검증
