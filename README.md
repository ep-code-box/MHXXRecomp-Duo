> [!IMPORTANT]
> **이 저장소는 [MHXX Recomp](https://github.com/SDK1175/MHXXRecomp)의 비공식 포크입니다 (레트로이드 포켓 듀오용 안드로이드).**
> 원작자의 허락을 받아 공개했습니다([SDK1175/MHXXRecomp#8](https://github.com/SDK1175/MHXXRecomp/issues/8)). 본 프로젝트는 안드로이드 지원을 중단했으므로,
> **이 포크에 관한 문제는 원작 저장소가 아니라 [이 포크의 Issues](https://github.com/ep-code-box/MHXXRecomp-Duo/issues)로** 알려 주세요.
> 버전은 `0.11.3-duo.N`처럼 표시되며, 멀티플레이는 같은 원작 버전(예: PC 0.11.3)과 맞춰 둡니다.
> **APK, 게임 파일, 키, 한글패치, 추출 데이터는 배포하지 않습니다.** 소스만 공개하며 각자 빌드해야 합니다.

## 레트로이드 포켓 듀오 포크에서 바뀐 것

최신 변경은 **`duo` 브랜치**에 반영합니다. [변경 내용](docs/changelog/duo.md)을 확인하고 기존과 같은 방법으로 빌드하세요.

👉 **[듀오 사용 설명서 (화면 사진)](docs/DUO_GUIDE.md)**

<img src="docs/images/duo/guide-quest.jpg" width="560" alt="듀오의 두 화면: 위는 게임, 아래는 퀘스트 지도와 정보">

현재 공개 소스: **0.11.3-duo.174** · 멀티 호환 기준: **MHXX Recomp 0.11.3**.
[릴리스와 변경 기록](https://github.com/ep-code-box/MHXXRecomp-Duo/releases/latest)에서 소스를 받을 수 있습니다.
게임 코드가 들어가는 APK는 각자의 게임 파일로 직접 빌드합니다.

**174에서 추가한 기능** — 친구 요청과 수락, 퀘스트 전용 패드 배치, 실험용 RyuLDN 연결과 집회소 장비 확인을 추가했습니다. [설정과 제한 사항](docs/changelog/duo.md) · [원작 PC판 영문 안내](https://github.com/SDK1175/MHXXRecomp/blob/75f9813/README.en.md)

**173에서 추가한 기능** — 친구 탭에서 방장이 새 참가를 잠그거나 헌터를 내보낼 수 있습니다. 친구 접속 상태와 초대에는 [지원 서버](server/README.md)가 필요합니다. 친구 접속 상태와 실험용 타격 지연 보정은 기본으로 꺼져 있습니다. [사용 방법](docs/changelog/duo.md)

**172에서 추가한 기능** — 조작 설정에서 버튼 배치를 그림으로 확인할 수 있습니다. 친구 탭의 코드 공유와 네트워크 탭의 진행 중 참가는 기본으로 꺼져 있습니다. 진행 중 참가는 실험용이며, 함께 플레이하는 전원이 호환 빌드에서 켜고 재시작해야 합니다. [지원 범위와 검증 현황](docs/research/duo-upstream-20270102.md)

원작 0.11.3 위에 다음을 더했습니다. 안드로이드 전용이며 PC 빌드는 원작과 같습니다. 날짜별 기록은 [docs/changelog/duo.md](docs/changelog/duo.md)에 있습니다.

- **아래 화면 도감**: 듀오의 아래 화면에 현재 퀘스트, 키퀘 진행과 선행 의뢰(세이브의 완료 기록), 찜 목록. 게임패드 입력은 계속 위 게임으로 갑니다.
- **하단 UI 이미지 포함 빌드 (duo.134부터)**: 본인 게임에서 이름판·창·배경·아이콘 이미지 8종을 빌드할 때 추출해 APK에 넣습니다. 게임 실행 전에도 APK 안의 그림을 사용하며, 별도 이미지 복사는 필요 없습니다. 추출 그림과 APK는 공유하지 않고 생성 도구만 공개합니다.
- **전투 패널**: 아이템·조합·액션 즐겨찾기, 게임 지도, 헌터 아츠, 대형 몬스터 약점, 수렵피리 곡(Alixknd 님의 [Hunting Horn Melodies HUD](https://gamebanana.com/mods/739370)를 바탕으로 다시 구현), 냥타 서포트 행동.
- **찜 목록**: 교복 세팅(하위·G급 템플릿, 출처 표시)이나 장비 하나를 ☆ 찜하면 세이브의 아이템 상자 기준으로 소재 진행도와 여러 찜의 합산 소재를 보여 주고, 부족한 소재는 퀘스트 화면에 표시합니다.
- **시뮬 빌더** (위 화면 포트 메뉴): 무기를 고르면 흔히 쓰는 스킬이 목표로 채워지고, 세이브의 진행도(마을·집회소 ★)로 지금 만들 수 있는 방어구·장식주와 상자의 호석으로 조합을 찾습니다. 결과는 아래 화면 찜 목록으로 보낼 수 있습니다.
- **세이브 도구** (포트 메뉴): 배포 냥이(DLC 스킬, 특별 고용 목록으로)와, 게임의 감정 규칙(부적별 스킬 표·슬롯 확률)으로 나올 수 있는 호석만 넣습니다. 타이틀 메인 메뉴에서는 세이브를 백업한 뒤 파일에, 게임 중에는 바로 넣습니다. 시뮬 빌더의 호석·장식주 등록은 게임 중 장비 상자·아이템 상자에 바로 넣습니다. 세이브를 직접 고치는 기능이니 쓰기 전 백업을 따로 해 두세요.
- **퀘스트 지도**: 게임의 사냥터 지도 위에 퀘스트 종류에 맞춰 표시합니다.
  대형 몬스터 ① 시작 → ② 이동 가능 → ③ 휴식 구역 / 잡몹 토벌은 퀘스트 배치 파일의 구역·마릿수 /
  납품은 그 아이템의 채집 구역(갈무리 소재면 그 잡몹 구역) / 포인트 퀘스트는 가장 비싼 정산 아이템 구역.
  몬스터 이동 순서는 자료가 없어 표시하지 않고, 실시간 위치 같은 게임 메모리 정보는 쓰지 않습니다.
- **장비 한글명**: 장비 화면과 같은 `ui/equipMsgData.arc`에서 활성 한글패치 이름을 읽습니다.
- **아이템 한 번에 받기**: 보상 상자·교역·객원 헌터·주머니→상자에서 A 한 번으로 끝까지, B·방향키로 중단 (원작의 "누르는 동안만"과 다릅니다).
- **아래 화면 선택 목록 튕김 수정**, 듀오용 드라이버(turnip) 선택과 Vulkan 로더.
- **개인판 기능 통합**: 본인이 만든 `MHXXRecomp*.tar` 묶음 가져오기와 기존 `MHXXRecomp` 폴더를 복사 없이 쓰는 방법을 함께 지원합니다. 개인용/공개용은 같은 릴리스 소스를 사용합니다.
- **업데이트 안내**: 실행 1분 뒤, 이후 30분마다 이 포크의 정식 릴리스를 백그라운드로 확인합니다. 새 버전은 게임 왼쪽 아래에 알리고, 설정 → 기타 → **릴리스 페이지 열기**에서 변경 내용을 볼 수 있습니다. **게임 중 업데이트 알림**으로 끌 수 있습니다. APK를 자동으로 내려받거나 설치하지 않습니다.
- **L3+R3 도감 창**: 도감을 게임 위 4:3 창으로 띄웁니다. 듀오에서 시험했고, 두 화면이 없는 기기는 미확인입니다([설명서](docs/DUO_GUIDE.md#l3r3-도감을-게임-위에-띄우기)).

**화면 예시** (아래 화면, 현재 퀘스트에 맞춰 자동으로 바뀝니다)

| 대형 몬스터: ① 시작 → ② 이동 → ③ 휴식 + 머무는 시간 | 잡몹 토벌: 나오는 구역과 마릿수 |
|---|---|
| ![대형 몬스터 퀘스트](docs/images/duo/quest-large.png) | ![잡몹 토벌 퀘스트](docs/images/duo/quest-small.png) |
| **납품: 채집 구역과 확률 (갈무리 소재면 그 잡몹 구역)** | **포인트 퀘스트: 가장 비싼 정산 아이템 구역** |
| ![납품 퀘스트](docs/images/duo/quest-delivery.png) | ![포인트 퀘스트](docs/images/duo/quest-points.png) |

<sub>앱의 그리기 규칙과 공개본 데이터로 만든 재현 이미지입니다. 지도 그림은 각자의 게임 파일에서 추출되며 저장소에는 들어 있지 않습니다.</sub>

**자료와 제약**
- 도감 자료는 각자 **자기 게임 파일, 한글패치, [MHGU 데이터베이스](third_party/mhgu-database/SOURCE.txt)(MIT)**로 만듭니다.
  안드로이드 빌드가 처음 한 번(그리고 자료 도구가 바뀔 때) 알아서 만들고, `mhgu.db`는 없으면 한 번 내려받습니다. 만든 JSON은 `.gitignore`로 빠지며 공유하지 마세요.
- 출현·휴식 구역과 채집 확률은 MHGU 데이터라 MHXX와 다를 수 있고, 화면에 "MHGU 참고"로 표시합니다.
- 구역별 머무는 시간은 게임 파일(`enemy\\map_info`)에서 직접 읽습니다. 육질·도구 효과는 MHGU 데이터베이스 값입니다.
- 포인트 퀘스트의 포인트는 정산 아이템 판매가와 같다고 가정했습니다.
- 레트로이드 포켓 듀오 한 대에서만 시험했습니다. AYN Thor 등 다른 두 화면 안드로이드 기기는 **미확인**이에요. 아래 화면은 기기 이름이 아니라 안드로이드의 보조 화면 기능으로 찾으므로 동작할 가능성은 높지만, 그래픽 드라이버·버튼 배치·화면 비율은 기기마다 다를 수 있습니다. 써 보시면 [Issues](https://github.com/ep-code-box/MHXXRecomp-Duo/issues)로 결과를 알려 주세요.

**빌드**: 처음이라면 👉 **[따라 하기 빌드 안내서](docs/BUILD_DUO.md)** (도구 설치부터 듀오 설치까지 순서대로, macOS 기준이며 윈도우·리눅스는 [맨 아래](docs/BUILD_DUO.md#윈도우리눅스에서)). 이미 익숙하면 요약:

```bash
# game/ 에 exefs·romfs, 한글패치는 game/0100C3800049C000/romfs (다른 곳이면 KOR_PATCH=경로)
make PLATFORM=android ABI=arm64-v8a DEVICE=duo   # 기기별: duo, duo-lite, thor(베이스/프로/맥스), thor-lite
```

`DEVICE`는 기기 CPU에 맞춘 게임 코드 최적화(-O2 + 그 CPU의 명령어)와 60fps 근처가 나오는 처음 렌더 해상도(듀오 1280×720, 실측 58~59fps)입니다. 해상도는 게임 설정에서 언제든 바꿀 수 있고, 다른 기기 값은 추정이라 [안내서](docs/BUILD_DUO.md#화면이-느리거나-흐릴-때)대로 알려 주시면 고쳐 둡니다. 빌드 기본값은 `0.11.3-duo.173`, 멀티 버전은 `0.11.3`입니다. 상대 PC도 MHXX Recomp 0.11.3을 사용해야 합니다.

---

## 원작 PC판 참고 자료

아래는 원작 PC판 안내입니다. Duo 설치와 업데이트는 위 포크 안내와 [Duo 설명서](docs/DUO_GUIDE.md)를 참고하세요.

<h1 align="center">MHXX Recomp</h1>

<p align="center"><b>몬스터헌터 더블크로스 Nintendo Switch Ver.</b>를 에뮬레이터 없이 PC에서 네이티브로 실행하는 포팅</p>

<p align="center">
  <a href="https://github.com/ep-code-box/MHXXRecomp-Duo/releases/latest"><img src="https://img.shields.io/github/v/release/ep-code-box/MHXXRecomp-Duo?style=flat-square&label=release&labelColor=1d1e22&color=c58a2e" alt="최신 릴리스"></a>
  <img src="https://img.shields.io/badge/platform-Windows-c58a2e?style=flat-square&labelColor=1d1e22" alt="Windows">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-c58a2e?style=flat-square&labelColor=1d1e22" alt="MIT"></a>
  <a href="https://github.com/morerokk/MHGURecomp"><img src="https://img.shields.io/badge/based%20on-MHGU%20Recomp-1d1e22?style=flat-square" alt="MHGU Recomp 기반"></a>
  <a href="https://mhxx-port-report.duckdns.org"><img src="https://img.shields.io/badge/%EC%A0%9C%EB%B3%B4-%EC%82%AC%EC%9D%B4%ED%8A%B8-c58a2e?style=flat-square&labelColor=1d1e22" alt="제보 사이트"></a>
</p>

> **게임 파일은 들어 있지 않습니다.** 본인 스위치에서 뽑은 본인 소유의 게임(일본판 + 1.5.1 업데이트)이 필요합니다.
> 이 프로젝트는 뽑는 방법을 안내하지 않으며, 게임 파일, 키, 그 링크를 제공하지 않습니다. 한글패치는 제작자가 배포하는 곳에서
> 따로 받아 주세요.

MHXX Recomp는 [MHGU Recomp](https://github.com/morerokk/MHGURecomp)를 포크해, 게임 코드를 PC용으로 다시 컴파일하고
스위치의 시스템과 그래픽을 PC에서 다시 구현해 **몬스터헌터 더블크로스 Nintendo Switch Ver. (일본판) 1.5.1**을 실행합니다.
한글패치를 그대로 쓸 수 있습니다.

## 주요 기능

| | |
|---|---|
| **런처** | 게임 파일 설치, 시작 전 설정(해상도, 창 모드, 모드), 바탕화면 바로가기, **자동 업데이트**(새 버전이 나오면 패치 노트와 함께 알려 주고 설치), **도구**(세이브 백업·복원, 모드 zip 설치, PC 사양 검사, 캐시 지우기, 문제 보고). 배경과 로고는 본인 게임 파일의 타이틀 화면에서 읽어 옵니다 |
| **게임 파일 설치** | 게임 원본(NSP / XCI), 1.5.1 업데이트(NSP), 본인 기기의 prod.keys, 한글패치(zip)를 고르면 런처가 복호화하고 업데이트를 합쳐 알아서 설치합니다 |
| **한글패치** | `MHXX_NX_1.5_kor_v2`를 모드로 그대로 사용. 설정 메뉴도 한국어 |
| **고해상도 렌더링** | 원하는 해상도와 화면비(울트라와이드 포함), 시야각, AMD FSR 3.1 업스케일, 이방성 필터링 16x |
| **고프레임** | 최대 240fps. 몬스터 움직임, 점프, 동시 입력 등을 고프레임에 맞게 보정 |
| **고해상도 텍스처** | 런처가 본인 게임 파일로 본인 PC에서 AI 업스케일(Real-ESRGAN)해 만듭니다. 장비 4배, 몬스터 2배. 그래픽카드 메모리를 재서 알맞은 설정을 추천합니다 |
| **편의 기능** | 마우스로 시점 조작, 마우스 휠 아이템바, 키보드·컨트롤러 버튼 바꾸기, 로딩 가속, 마을 이벤트 빨리 넘기기, 다른 창을 볼 때 FPS 낮추기, 게임 중 업데이트 알림 |
| **게임 버튼 아이콘** | 게임 안 버튼 표시(안내 문구, HUD, 아이템 바, 로비)를 Xbox / PlayStation / 키보드로. 버튼·키 설정을 그대로 따라가고, 바꾸면 바로 반영 |
| **설정 메뉴 (F1)** | 게임 중 언제든 열리는 설정 메뉴. 테마 4종(더블 크로스 포함). 런처로 / 바탕화면으로 나가기 |
| **모드와 치트** | 모드 폴더(불러오는 순서, 충돌 확인), 치트 파일. **영문판(MHGU) Forge 플러그인**을 고치지 않고 그대로 사용(실험적, [확인 목록](docs/gu-plugins.md)) |
| **멀티플레이** | 라드민·하마치 같은 가상 LAN 또는 주소로 직접 접속, 버전 확인. **음성 채팅**(누르고 말하기 / 항상 켜기, 잡음 제거, 사람별 음량, 말하는 사람의 헌터 이름 표시) |

## 시작하기

1. [Releases](https://github.com/SDK1175/MHXXRecomp/releases)에서 `Windows-MHXXRecomp.<버전>.zip`을 받아 새 폴더에 풉니다(예: `C:\Games\MHXXRecomp`, `D:\Games\MHXXRecomp`). **`Program Files`, 바탕화면, 문서 폴더는 피해 주세요**: 관리자 권한이나 OneDrive 동기화 때문에 업데이트·모드·캐시 저장이 실패할 수 있습니다.
2. `mhxx-launcher.exe`를 실행합니다.
3. **게임 파일 설치** 화면에서 게임 원본, 업데이트, prod.keys, (한글패치)를 고르고 **설치**.
4. **게임 시작**.

자세한 사용법은 **[플레이 매뉴얼](docs/manual.md)** 을 보세요. 조작, 설정, 고해상도 텍스처, 문제 해결이 정리되어 있습니다.

## 필요 사양

| | |
|---|---|
| OS | Windows 10 / 11 64비트 |
| CPU | AVX2를 지원하는 CPU (대략 2014년 이후의 Intel Core / AMD Ryzen). 셀러론·펜티엄 실버 같은 저전력 CPU는 대부분 지원하지 않습니다 |
| 그래픽카드 | Vulkan 1.2 지원, 메모리 1GB 이상. 고해상도 텍스처(장비+몬스터)는 4GB 이상 권장 |
| 게임 | 몬스터헌터 더블크로스 Nintendo Switch Ver. **일본판 + 1.5.1 업데이트** (타이틀 ID `0100C3800049C000`) |

## 업데이트 내역

| 버전 | 이름 | 내용 |
|---|---|---|
| [0.10.13](docs/changelog/0.10.13.md) | | 한글 채팅·이름 입력, IAI SLASH HELM BREAKER(라이즈 태도 기술) 모드 동작, 멀티 R3 동의 안내 개선 |
| [0.10.12](docs/changelog/0.10.12.md) | | 퀘스트 종료 후 R3로 바로 귀환(멀티는 전원 동의), 집회소에서 마을 퀘스트(인원별 체력), 고프레임 몬스터 수정 2개 |
| [0.10.11](docs/changelog/0.10.11.md) | | 타이틀 화면 B 종료, F1 메뉴가 패드 배치를 따름, 긴급 퀘스트 클리어 공유, Faster Field Hunter 모두 채집 동작 |
| [0.10.10](docs/changelog/0.10.10.md) | | Key Quest Markers·World(like) Sharpness Gauge 플러그인 동작, 플러그인 메모리 겹침으로 튕길 수 있던 문제 수정 |
| [0.10.9](docs/changelog/0.10.9.md) | | MHGU Skill Simulator(덥크용 수정판) 동작, 플러그인 메모리 46MB, 플러그인 마우스·키 입력과 한글 |
| [0.10.8](docs/changelog/0.10.8.md) | | MHGU Utility 플러그인 동작(한글판 별도), 영문판 텍스처 모드를 덥크에 옮겨 넣기, 플러그인 창 마우스·키보드 입력 |
| [0.10.7](docs/changelog/0.10.7.md) | | 한글 패치 글꼴을 페이퍼로지로 선명하게, 와이드 HUD 실험적 표시, 허브 서버 개인정보 안내 |
| [0.10.6](docs/changelog/0.10.6.md) | | 0.10.5 배포 파일 재빌드 (기본 허브 서버, 기타 탭 정리가 빠졌던 것) |
| [0.10.5](docs/changelog/0.10.5.md) | | 라드민 없이 인터넷 멀티(프로젝트 허브 서버), 기타 탭 정리, 자이로 센서 전달(모드용), 플러그인 호환 목록 갱신 |
| [0.10.4](docs/changelog/0.10.4.md) | | 게임이 튕기면 런처가 문제 보고를 권함, 런처 창 크기, 영문판 플러그인 호환 목록 갱신 |
| [0.10.3](docs/changelog/0.10.3.md) | | DL(이벤트) 퀘스트 한글로 표시, 3DS / 스위치 세이브 가져오기, 깃허브 이슈 한국어 양식 |
| [0.10.2](docs/changelog/0.10.2.md) | | HUD 옆 1픽셀 선 수정, 넓은 화면에서 동반자 창이 움직이던 것 수정, 고해상도 텍스처 생성 중 드라이버 재시작 대비, 문제 보고에 이전 런처 기록 포함, 설명서 0.10 정리 |
| [0.10.1](docs/changelog/0.10.1.md) | | 다른 창을 볼 때 30fps로 낮추기(백그라운드 FPS), 게임 중 업데이트 알림 |
| [0.10.0](docs/changelog/0.10.0.md) | | 음성 채팅(잡음 제거, 헌터 이름 표시), 게임 버튼 아이콘(Xbox / PlayStation / 키보드), 영문판 Forge 플러그인 지원(실험적), 로딩 대기 단축, 21:9 컷신 검은 띠 수정, 그리기 속도 개선, 원본 포팅의 수정 사항(진동, 고해상도 컷신, 고프레임 동시 입력 등) |
| [0.9](docs/changelog/0.9.md) | | 고프레임 보정, 로딩 시간 단축(41초 → 10초), 21:9 화면 수정, 멀티 버전 확인·가상 LAN 방 찾기, 런처·게임이 꺼지지 않던 문제 수정, 7z·폴더 모드 설치 |
| [0.8.2](docs/changelog/0.8.2.md) | | 고해상도 텍스처를 처음 만들 때 런처가 꺼지던 문제 수정 |
| [0.8.1](docs/changelog/0.8.1.md) | | 고해상도 텍스처 설정이 저장되지 않던 문제 수정 |
| [0.8](docs/changelog/0.8.md) | | 런처 자동 업데이트, 도구(세이브 백업·복원, 모드 zip 설치, PC 사양 검사, 캐시 지우기, 문제 보고), 실행 파일 이름 `MHXX Recomp.exe` |
| [0.7](docs/changelog/0.7.md) | 하이레조 헌팅 | 런처에서 고해상도 텍스처 만들기, 그래픽카드에 맞춘 텍스처 설정, 이전 팩 가져오기 |
| [0.6](docs/changelog/0.6.md) | | 런처의 게임 파일 설치 (NSP / XCI + 키 + 한글패치) |
| [0.5](docs/changelog/0.5.md) | | 런처, 나가기 선택, 더블 크로스 테마, 시작 시 흰 창 수정 |
| [0.4](docs/changelog/0.4.md) | | 이방성 필터링, 텍스처 덤프와 교체 |
| [0.3](docs/changelog/0.3.md) | | 해상도, 화면비, 시야각, FSR, 고프레임 보정 |
| [0.1](docs/changelog/0.1.md) · [0.2](docs/changelog/0.2.md) | | 첫 실행, 로딩 가속, 마우스 시점, 휠 아이템바, 컨트롤러 버튼, 한국어 메뉴 |

## 문제가 생기면

- **[제보 사이트](https://mhxx-port-report.duckdns.org)**: 버그, 기능 요청, 플러그인 문제. 회원가입·GitHub 계정 없이 쓸 수 있고,
  스크린샷은 본문에 붙여 넣고 로그·zip은 첨부합니다. 포팅용 모드(대장간 모드, 스킬 시뮬레이터, Utility 한국어판)도 받습니다.
  IP 주소는 저장하지 않습니다([개인정보 안내](https://mhxx-port-report.duckdns.org/privacy)).
  지금 허브 서버에 열린 집회소와 접속 중인 헌터 수는 [허브 현황](https://mhxx-port-report.duckdns.org/hub)에서 볼 수 있습니다.
- GitHub 계정이 있다면 이 저장소의 [Issues](https://github.com/SDK1175/MHXXRecomp/issues)에 런처 **도구 → 문제 보고**로
  만든 zip(로그와 PC 사양이 들어 있음)을 첨부해 올려 주세요.
- [구글 폼](https://docs.google.com/forms/d/e/1FAIpQLScC3lvrLqtWjTighlP7S_UbcYKcbeIt0gnN29hMizKGI6MA5Q/viewform)도 그대로 받습니다 (기능 추천, 불편했던 점).

**원본 MHGU Recomp 저장소에는 MHXX 문제를 올리지 말아 주세요.**

## 크레딧

- **[MHGU Recomp](https://github.com/morerokk/MHGURecomp)** — Rokk(morerokk)와 기여자들. 이 프로젝트의 거의 모든 기반입니다.
  원본 README는 [docs/README.MHGU.md](docs/README.MHGU.md)에 그대로 남겨 두었습니다.
- **LAS Recomp**, Forge, Dear ImGui / cimgui, AMD FidelityFX FSR 3.1, FSR-Vulkan, VulkanMemoryAllocator, FFmpeg, SDL —
  [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)
- **한글패치** — 패치 제작자분들. 이 프로젝트에는 포함되지 않습니다.
- **Real-ESRGAN** (xinntao) — 고해상도 텍스처를 만들 때 런처가 내려받아 사용합니다.

## 라이선스와 법적 안내

이 저장소의 코드는 원본과 같은 [MIT 라이선스](LICENSE)입니다. 이 라이선스는 게임이나 게임 코드에는 적용되지 않으며, 빌드가
만드는 재컴파일된 게임 코드(`mhgugame.dll`)도 마찬가지입니다.

이 프로젝트는 캡콤, 닌텐도와 관련이 없고 승인받지 않았습니다. 몬스터헌터는 캡콤의 상표입니다. 저장소에는 게임 코드, 데이터,
키가 없으며, 프로그램은 사용자가 제공한 사본에서 그것들을 읽습니다. 고해상도 텍스처도 배포하지 않습니다. 게임을 구매해
개발사를 지원해 주세요.

---

<sub>개발자용: 소스에서 빌드하는 방법은 [docs/BUILD.md](docs/BUILD.md), 개발 기록은 [docs/devlog.md](docs/devlog.md).</sub>
