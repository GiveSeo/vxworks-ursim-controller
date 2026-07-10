# VxWorks 빌드

VxWorks 7 SDK(Wind River Workbench 또는 커맨드라인 `vxprj`/`cmake` 툴체인)가
필요하다. Wind River 라이선스가 있는 환경 기준으로 정리한다.

## 1. 커널 요구 사항 (VSB)

VxWorks Source Build(VSB)를 만들 때 아래 컴포넌트가 포함돼야 한다.

- `INCLUDE_NET_INIT`, `INCLUDE_IPV4` — TCP/IP 스택
- `INCLUDE_BSD_SOCKET` — `socket()/connect()/send()/recv()` BSD 소켓 API
- `INCLUDE_DUAL_STACK` (IPv6도 쓴다면) — 이 프로젝트는 IPv4만 쓰므로 필수는
  아님
- `INCLUDE_POSIX_THREADS` 또는 `INCLUDE_SEM` 계열 — `semMCreate`/`semBCreate`
  사용
- 개발 중에는 `INCLUDE_SHELL` — 커널 셸에서 `ursimControllerStart()` 를 직접
  호출해 테스트하기 위함

vxsim(시뮬레이터) 타깃을 쓸 경우 Wind River가 제공하는 vxsim BSP 기본 VSB
설정에 위 항목이 대부분 이미 포함돼 있다.

```bash
vxprj vsb create -bsp itl_generic_vxsim_linux VSB_DIR
vxprj vsb build VSB_DIR
```

(vxsim BSP 이름은 Wind River 배포판/버전에 따라 다를 수 있다 — Workbench의
"New VSB" 마법사에서 `vxsim` 계열 BSP를 선택하면 된다.)

## 2. 이미지 프로젝트 (VIP)와 앱 컴포넌트

```bash
vxprj vip create -bsp itl_generic_vxsim_linux -vsb VSB_DIR VIP_DIR
```

`src/CMakeLists.txt`는 이 저장소의 소스를 VxWorks 앱 컴포넌트로 등록하기
위한 최소 설정이다. VIP에 이 디렉터리를 컴포넌트로 추가한 뒤 빌드하면
`ursim_controller` 정적 라이브러리가 커널 이미지에 링크된다.

```bash
cd VIP_DIR
vxprj component add ursim_controller  # src/CMakeLists.txt 기준 컴포넌트 이름
vxprj build
```

## 3. vxsim 실행

```bash
cd VIP_DIR/default
./vxWorks &          # vxsim 이미지를 리눅스 프로세스로 실행
```

vxsim은 부팅하면서 커널 셸 콘솔을 연다. 여기서 `docs/SETUP_UBUNTU.md`의
절차대로 `ursimControllerStart("127.0.0.1")` 을 호출한다.

## 4. 실제 타깃으로 옮길 때

- `vxsim` BSP 대신 실제 보드 BSP로 VSB/VIP를 다시 만든다.
- 소스(`src/`)는 그대로 재사용 가능 — BSD 소켓/`taskLib`/`semLib`만 쓰므로
  BSP에 종속적인 코드가 없다.
- 네트워크 인터페이스 설정(고정 IP 등)만 타깃 환경에 맞게 부트라인/`ifconfig`
  로 조정하면 된다.

## 참고

이 저장소 자체에는 VxWorks 벤더 SDK가 포함돼 있지 않다 (라이선스 제품이라
저장소에 넣을 수 없음). CI에서 자동 빌드는 하지 않으며, Wind River SDK가
설치된 환경에서 수동으로 빌드/검증한다.
