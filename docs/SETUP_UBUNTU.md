# Ubuntu에서 URSim 띄우고 VxWorks와 연결하기

## 1. URSim을 Docker로 실행

Docker와 docker compose 플러그인이 설치돼 있어야 한다.

```bash
cd scripts
./run_ursim.sh            # docker compose up -d 래퍼
```

`scripts/docker-compose.yml`은 공식 URSim 이미지를 사용하고, 컨트롤러가
쓰는 포트를 전부 호스트에 그대로 노출한다.

```yaml
services:
  ursim:
    image: universalrobots/ursim_e-series
    container_name: ursim
    ports:
      - "29999:29999"   # Dashboard Server
      - "30001:30001"   # Primary Interface
      - "30002:30002"   # Secondary Interface
      - "30003:30003"   # Real-Time Interface (legacy)
      - "30004:30004"   # RTDE
      - "6080:6080"     # noVNC (브라우저로 URSim 화면 보기, 선택)
    networks:
      - ursim-net

networks:
  ursim-net:
    driver: bridge
```

기동 후 `http://<Ubuntu IP>:6080/vnc.html` 로 접속하면 URSim 화면(폴리스코프)을
브라우저에서 볼 수 있다. 최초 부팅 시 안전 설정 마법사를 한 번 통과시켜야
한다 (기본값으로 넘어가면 됨).

컨테이너 IP 확인:

```bash
docker inspect -f '{{.NetworkSettings.Networks.ursim-net.IPAddress}}' ursim
```

포트를 호스트에 그대로 매핑했으므로, 같은 Ubuntu 호스트에서는 컨테이너 IP
대신 `127.0.0.1`로도 접근할 수 있다.

## 2. VxWorks(vxsim)에서 접근하기

`vxsim` 타깃은 Ubuntu 호스트의 네트워크 스택을 그대로 쓰는 사용자 프로세스로
동작하므로, 호스트에서 보이는 주소(`127.0.0.1` 또는 Docker 브리지 IP)로 바로
연결할 수 있다. 실제 하드웨어 타깃을 쓴다면:

- 타깃과 Ubuntu 호스트를 같은 L2 네트워크(스위치/공유기)에 연결
- URSim 컨테이너 포트를 `0.0.0.0`으로 바인딩(위 compose 설정 그대로면 됨)
- 컨트롤러 코드에는 호스트의 LAN IP를 넘기면 된다 — 코드 변경 불필요

## 3. 컨트롤러 실행

VxWorks 커널 셸(vxsim 콘솔 또는 타깃 시리얼 콘솔)에서:

```
-> ursimControllerStart("127.0.0.1")
```

정상 동작 시:

1. Dashboard 로그: `power on` → `brake release` → `robotmode` 가 `RUNNING`
   이 될 때까지 몇 초 간 폴리스코프에서 팔이 초기화되는 것을 (noVNC로) 볼 수
   있다.
2. RTDE 수신 태스크가 관절 각도를 주기적으로 로그로 찍는다.
3. 데모 `movej` 스크립트가 전송되고, noVNC 화면에서 팔이 움직인다.

## 4. 정리

```bash
cd scripts
docker compose down
```

## 문제 해결

- **Dashboard 연결은 되는데 `power on` 응답이 없다**: URSim이 아직 완전히
  부팅 중일 수 있다 (컨테이너 로그에서 `Booting` 관련 메시지가 사라질 때까지
  대기).
- **RTDE 핸드셰이크가 실패한다(`accepted=0`)**: URSim 버전이 요청한 프로토콜
  버전(2)을 지원하지 않는 경우다. `docs/PROTOCOL.md`의 버전 협상 부분을
  최신 URSim 이미지 태그에 맞게 조정해야 할 수 있다.
- **noVNC 화면에서 안전 설정 경고가 떠 있다**: 최초 1회는 폴리스코프에서
  안전 설정 마법사를 완료해야 Dashboard 명령이 정상 동작한다.
