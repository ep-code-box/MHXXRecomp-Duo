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
| 12a9d8a | 모션 시작 순간 나오는 헌터 공격(대검 모아베기)의 판정을 30fps 자세로 | 넣음 (duo.145, atkstep.c 그대로) |
| 99ad409 | 60fps 넘으면 몬스터 제자리 고정이 한 업데이트 늦게 끝남 (게릴라 벽 매달리기) | 넣음 (duo.145, poslock.c, 0x2bf380) |
| a019c00 | 헌터·몬스터 몸 밀어내기를 30fps 업데이트에만 | 넣음 (duo.145, pushstep.c, 0x379b10 / 0x379b38). 디버그 도구(dummy.c, emtrace)는 뺌 |
| ac914fc | 차지액스 R+X: 높은 프레임에서 R을 X·A 기다리며 잠깐 붙잡음 (#557) | 넣음 (duo.145, combowin.c + gen.py 0x4a4ac8). GU의 가상 WeaponR 비트는 이 포크에 없어 0 |
| 8a0be76, e1c0cbe, e07d5d3, 7d9007e | 인터프리터·후크 찾기 빠르게 | 보류: 듀오는 GPU 한계라 체감 적음 |
| b9af54e, b102145, 669581b, 461affb, 20e7a52 | 다른 GPU·스팀덱, VSync 방식 추가, 최소화 복구 | 안 함: 듀오와 무관하거나 옵션만 늘어남 |
| 4a6a1cb, 451306c | 몬스터 경계 게이지, 도도부랑고 회전 | 원본 MHXX에 이미 있음 (e53f3da) |
| e48a4a5, 3df19ba | 세 버튼 입력, 콤보 남은 버튼 | 원본 MHXX에 이미 있음 (8471135) |
| 0e4e158 | 컷인 카메라 | 원본 MHXX에 이미 있음 (e17e90b) |
| 2011885 | FixWalkCycle (마을 걷기 모션) | 안 함: MHXX에 그 기능 자체가 없음 |
| f71921a | 위아래 화면 바꾸기 | 안 함 (사용자 결정) |
| f461327, 16148eb, 63228e0 | 쓰기 추적 | 안 함: 이 포크는 자체 mprotect 방식 |
| c0c33f2, 7920f93 | 로딩 | 안 함: 기기에서 목록 0.2초, 캐시 이미 있음 |
| eba0be8 | 드라이버 호환 모드 (인텔 UHD의 "vkQueueSubmit failed: -4") | 안 함: 듀오에선 그 오류가 없고, 켜면 ASTC를 CPU가 풀어 느려짐. MHXX에서도 같은 제보가 나오면 PC용으로 다시 검토 |
| 71319f0, 8c83116, 6bbb8f0 | 네트워크·파일·플러그인·커널·NVN 오류 처리, 글꼴 파일 검사 | 넣음 (duo.167). HDR·JIT처럼 이 포크에 없는 기능의 부분은 뺌 |
| 494dfe3, 7f230fa, 3ecd10a, c7fa719, 3803d08 | 읽기 실패한 파일 다시 읽기, 경로 정리 | 넣음 (duo.167, partmodel.c). 주소는 디스어셈블로 찾음 |
| 2668dbe, ff9c689 | NEON 데이터 처리 명령 전부 | 넣음 (duo.167). JIT 부분은 뺌. 명령별 비교 시험은 못 함 |
| 90e8669, 3433bc1, f3294f2 | 플러그인 텍스처 정리, 종료 때 Vulkan 잠금 | 넣음 (duo.167) |
| 358a1bf, caafb98, 87100e4 | 넓은 화면·16:10 HUD | 넣음 (duo.167). caafb98의 창별 기준점은 MHXX에 자체 방식이 있어 뺌 |
| 8e77e0b | 프레임 생성 (라이트 / FSR) | 넣음 (duo.167), 기본 꺼짐, HDR 부분 뺌. 실기 미확인 |
| ee5ffcd, 1323aa2, 2a5ed5a, 00d358d, e19f2d2 | Game Actions | 못 넣음: 바탕이 되는 runtime/actions.c가 MHXX에 없음 |
| c97f610 | 멀티 지연 보정 | 못 넣음: 바탕이 되는 hitsync가 MHXX에 없음 |
| 422b6da | 드라이버 선택 | 안 함: 바탕이 되는 vk_driver.c가 없고, 듀오는 자체 드라이버 선택이 있음 |
| 3fd2041, fe57455, 80a8023 | 진단용 로그 | 안 함 |
| 0a04ddc, ea60362, a5fdd9f, 20b04b9, 162604d | 모드 제작 문서, GitHub 작업 파일 | 안 함: MHGU 전용 |
| (2026-12-26 확인) | MHGU 0.24.1까지 살펴봄 | |
| (2026-12-19 확인) | MHGU master ac914fc(12-18)까지 살펴봄 | |

## 2027-01-01 추가 검토 (duo.168)

`master 840e356`까지 65개 커밋을 확인했다. 파이프라인 표 확대(cca88bf), 저해상도 하단 HUD(682d7db),
지도 고정 프레임(c78afc1), FSR 수정(a628cf1/217e803/200eec0/778053c)을 선택 반영했다.
MHXX 0.11.3의 인터프리터 한도 확대도 반영했다. [전체 적용/보류 목록과 검증](../research/duo-upstream-20270101.md).
전투 중 참가·전용 hitsync·대형 subsdk 배치는 아직 이 포크에서 지원한다고 보지 않는다.
