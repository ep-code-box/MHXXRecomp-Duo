# MHGU Recomp에서 가져온 것 (공개 포크 duo 브랜치)

기준: MHGU Recomp `master`(morerokk/MHGURecomp, 원격 `mhgu`)와 갈라진 곳 ebe50a3(0.14.2). 주소 대응은
[mhgu-port-map.md](mhgu-port-map.md) — `tools/duo/gu_port_map.py`로 만든다:

```bash
tools/venv/bin/python tools/duo/gu_port_map.py fb4ce81 b109b1b 4a6a1cb 451306c e48a4a5 3df19ba 0e4e158 9ecf9ea 2a411a9 c6c13e9 90d4f91 f22f026 aaddf15 f29581c 9dd7909 207a7d5 e2258fa 1373663 676a64b 038bd40 2011885 > docs/mhgu-port/mhgu-port-map.md
```

대응표 검증: 원본 MHXX(origin/mhxx)가 손으로 찾아 둔 주소 9개(atkstep 0x36678c, hatestep 0x2b9ae8 / 0x2bacd4, emtrace
0x2ba564, Duramboros 0x10d0f7c / 0x10d0fac, stageview 0x5d30a8 / 0x5d312c / 0x5d327c)가 `gu2xx.h`로 옮긴 값과 모두 같다.
`gu2xx.h`의 범위는 명령어(즉시값 포함)가 같은 코드라, 그 안의 함수가 읽는 구조체 오프셋도 같다.

## 상태

| MHGU 커밋 | 내용 | 상태 |
|---|---|---|
| 871f161 | 안드로이드 오디오 10ms, 스틱 입력 즉시 | 넣음 (duo.137) |
| 9ecf9ea | 오디오 스레드 가볍게 | 넣음 (duo.137) |
| 9ecf9ea | 프레임 제한: 시계 반복 읽기 대신 잠자기 (limiter.c) | 넣음 (duo.140) |
| 7f9fcd6 | StickCameraSmoothing | 넣음 (duo.137) |
| d982601 | UI 스레드 코어 100% (SDL poll sentinel) | 넣음 (duo.138) |
| 5756d71 | FPS 아래 온도 표시 | 넣음 (duo.139) |
| 4b242fc, 4520018 | 기기 진동기로 진동, 멈춘 진동 끄기 | 넣음 (duo.139) |
| fb4ce81, b109b1b | 공격 판정 창 (30fps 기준) | 원본 MHXX에 이미 있음 (15bb40f) |
| 2a411a9 | 기인 베기(Spirit Reckoning) 마지막 베기 앞쪽 판정 | 넣음 (duo.140) |
| c6c13e9, 90d4f91, f22f026, aaddf15, f29581c | 관통탄·관통 화살 히트 간격, 치명 거리 | 넣음 (duo.140, shellstep.c) |
| 9dd7909 | 가노토토스 물에서 뛰어오르기 | 넣음 (duo.140, emjump.c) |
| 207a7d5 | 셀타스 퀸 들어올리기 | 넣음 (duo.140, emjump.c) |
| 038bd40 | 우로크토르 땅속 도약 | 넣음 (duo.140, emjump.c + gen.py) |
| e2258fa | 아칸토르 꼬리 휘두르기 회전 | 넣음 (duo.140, emturn.c + gen.py) |
| 1373663 | 발리스타 상하 조준 속도 | 넣음 (duo.140, ballista.c + gen.py). 마우스 조준 부분은 뺌 |
| 676a64b | 무피 들고 달리기 속도 | 넣음 (duo.140, plcarry.c + gen.py) |
| 4a6a1cb, 451306c | 몬스터 경계 게이지, 도도부랑고 회전 | 원본 MHXX에 이미 있음 (e53f3da) |
| e48a4a5, 3df19ba | 세 버튼 입력, 콤보 남은 버튼 | 원본 MHXX에 이미 있음 (8471135) |
| 0e4e158 | 컷인 카메라 | 원본 MHXX에 이미 있음 (e17e90b) |
| 2011885 | FixWalkCycle (마을 걷기 모션) | 안 함: MHXX에 그 기능 자체가 없음 |
| f71921a | 위아래 화면 바꾸기 | 안 함 (사용자 결정) |
| f461327, 16148eb, 63228e0 | 쓰기 추적 | 안 함: 이 포크는 자체 mprotect 방식 |
| c0c33f2, 7920f93 | 로딩 | 안 함: 기기에서 목록 0.2초, 캐시 이미 있음 |
| eba0be8 | 드라이버 호환 모드 (인텔 UHD의 "vkQueueSubmit failed: -4") | 안 함: 듀오에선 그 오류가 없고, 켜면 ASTC를 CPU가 풀어 느려짐. MHXX에서도 같은 제보가 나오면 PC용으로 다시 검토 |
