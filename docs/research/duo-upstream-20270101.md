# Duo 업스트림 선택 반영 — 2027-01-01

검토 기준은 Duo `8426e66`, MHXX `aab803d..75f9813`, MHGU `162604d..840e356`(65커밋, 병합 포함).
전체 MHGU 병합이 아니라 아래 항목만 이식했다. MHXX 새 커밋 중 `125e630`의 패치 함수/범위 한도
512→2048과 `208fb7e`의 릴리스/모드 지원 문서를 반영했다. `75f9813`의 원작 README는
Duo의 별도 안내를 덮어쓰므로 가져오지 않았다. 기준 버전은 `0.11.3-duo.168`, NET_VERSION은 0.11.3.

## 반영 결과

- Vulkan 파이프라인 표가 반쯤 차면 증가하도록 해, 8192개 이후 새 배경/모델 draw가 사라지던 문제 수정.
- 항상 통과하는 stencil test가 남아 있어도 하단 HUD를 기록. 960x540/FSR Performance 누락 수정.
- 지도 원본 프레임을 고정해 지도 아이템을 받기 전 작은 구역 그림으로 과도하게 확대하지 않음.
  Duo의 map1/헌터아츠 배치·터치·냥터 전환은 유지. 새 원본 좌표는 GU에서 온 것으로 MHXX 실기 미확인.
- FSR의 protected 메모리 제외, New Locks 첫 프레임 초기화/수명 수정, Lanczos 표 사용,
  FSR의 `log2(render/output)-1` mip bias. SGSR 2는 기존 bias 유지, Vulkan 기기 한도로 음수 bias 제한.
- Android SDK에서 이미 사라진 작업 폴더를 가리키는 NDK 심볼릭 링크는 자동 탐색에서 제외.
  설치된 NDK 28로 simbuilder를 재컴파일해 오래된 NDK 30 객체의 `__hash_memory` 링크 오류 해결.
- 개인/공개 Git 이력의 커밋 수 차이로 새 APK가 이전 개인판보다 낮게 매겨지던 versionCode 수정.
  `major*100000000 + minor*1000000 + patch*10000 + duo`로 계산(이번 APK 11030168 > 이전 개인판 1145).

## 확인

- Android arm64 Duo APK 전체 빌드, APK 서명, 패키지 버전/ABI 확인.
- 실제 exec.c 표/해시 함수를 쓰는 `tests/test_pipeline_table.py`: ASan/UBSan,
  20000개, 재할당 후 포인터 유지, 기존 항목 조회, 메모리 할당 실패 경로 통과.
- MHGU에서 온 `test_fsr_memory.cpp`/`test_fsr_schedule.cpp`: host clang++로 실행 통과.
  protected type만 있는 경우 거부, New Locks 초기화·discard 제외 등 검사. GPU 실행 검사는 아님.
- `test_settings.c`: INI/설정 회귀 및 FSR 전 quality mip bias, SGSR 2 유지, 환경변수 override 통과.
  테스트용 로그 함수만 host stub 사용.
- `test_bottom_hud.c`: ASan/UBSan으로 헌터/냥터, 하단 배치·터치·가림·늦은 프레임 회귀 통과.
- vendored FFX CURRENT_SHA256SUMS 갱신/전체 확인, `git diff --check` 통과.
- 기존 `test_settings_locale.py`는 한국어·스페인어 표를 하나로 읽어 중복 키로 실패한다.
  해당 테스트와 locale 원본은 이번 작업에서 바뀌지 않았으며 기존 실패로 기록한다.
- 기기에 설치/실행하지 않았다. 사냥·멀티·FSR 화질/프레임 비용은 실기 미확인.

## MHGU 전체 검토 목록

| 커밋 | 변경 | 판단 |
|---|---|---|
| `ef6f8a1` | Village quests in Hub: release the old quest list on L / R (#573) | 보류 — MHXX 목록 작업은 자체 비동기 처리·동기 preload·vq archive 유지가 필요. GU의 리소스 소유권/새 UI 필드와 함께 검증할 별도 포트 |
| `f9dc3c7` | Village quests in Hub: no more freeze on L / R (#573) | 보류 — MHXX 목록 작업은 자체 비동기 처리·동기 preload·vq archive 유지가 필요. GU의 리소스 소유권/새 UI 필드와 함께 검증할 별도 포트 |
| `47827ca` | Village quests in Hub: all of a mod's quests after an area load (#573) | 보류 — MHXX 목록 작업은 자체 비동기 처리·동기 preload·vq archive 유지가 필요. GU의 리소스 소유권/새 UI 필드와 함께 검증할 별도 포트 |
| `bfd029a` | Forge: raise module/plugin limit from 128 to 512 | 보류 — 최종 256플러그인 변경은 모듈별 할당 추적/재로딩/추가 영역과 묶임. Duo는 이미 별도 46MB 플러그인 영역 사용 |
| `378892a` | Merge pull request #611 from Scrimas/fix/573-quest-list-leak | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `677045c` | Village quests in Hub: a quest that fails to load no longer locks the counter up | 보류 — MHXX 목록 작업은 자체 비동기 처리·동기 preload·vq archive 유지가 필요. GU의 리소스 소유권/새 UI 필드와 함께 검증할 별도 포트 |
| `cf85749` | Fix periodic hitches where video memory is slow to write (#608) | 보류 — 문제 대상은 느린 discrete VRAM. Duo는 통합 메모리이며 staging ring을 하나 더 유지하는 변경의 실익 미확인 |
| `40a12b1` | Frame generation: no more freeze on Alt+Tab (AMD, Windows) | 보류 — Windows Alt+Tab의 pacer/swapchain 소유권 변경. Duo의 HDR 없는 Android surface 복구·캡처 경로와 함께 실기 검증 필요 |
| `267ed77` | Merge pull request #615 from Huss3A/fix/framegen-alt-tab | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `da4f555` | Frame generation: screenshots wait for the picture's layout change | 보류 — Windows Alt+Tab의 pacer/swapchain 소유권 변경. Duo의 HDR 없는 Android surface 복구·캡처 경로와 함께 실기 검증 필요 |
| `cca88bf` | Fix scenery and models missing once 8192 pipelines are known (#617) | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `75300b3` | Forge menu scale: a setting in the Mods tab (#607) | 보류 — Forge 메뉴 편의 기능. Duo 자체 메뉴/ImGui 미러·기존 플러그인 목록과 함께 별도로 이식 |
| `c78afc1` | Dual screen: the map panel no longer zooms in before a map is taken (#616) | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `682d7db` | Dual screen: the panels show at 960x540 and FSR Performance at 1080p too | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `07c95fd` | Room for four times as many loaded files (#573) | 보류 — GU 리소스 관리자 확장 패치 69개. MHXX 명령어·할당 크기·전역 주소를 모두 확인하지 않고 적용하지 않음 |
| `f45dd1b` | Late join: a hub's quest can be joined after its host has departed | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `0bb0424` | Late join: works with emulator players in crossplay hubs | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `6f23251` | Merge pull request #622 from Huss3A/feat/late-join | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `30245ba` | Late join: no more failed quests while a newcomer loads, HP and faints as in the quest (#622) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `c98e6d5` | Autokick: no more kicks over a single bad reading, or once the quest is over | 보류 — MHXX에 없는 hitsync의 자동강퇴 판정 확장/오탐 수정 |
| `b1663a7` | Late join: later monsters come to a newcomer too, and the quest's progress is right (#622) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `c341177` | Late join: deliveries carry over to a newcomer (#622) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `5ac30f6` | Late join: the supply box shows what is already taken (#622) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `5429a12` | Late join: a quest that ends while somebody is loading in ends for them too (#622) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `c89ac48` | Late join: the quest's data goes out only when somebody needs it (#622) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `834b001` | Mods: old merged archives are removed, and the game's own files' stamps don't count | 보류 — Duo의 RomFS/아카이브 구현은 이 GU 기반과 다름. 자동 캐시 삭제는 프로세스 간 잠금·원본/모드 판정도 함께 필요. 대형 모드 준비 화면은 별도 포트 대상 |
| `1839fbc` | Item bar: the wheel plays the game's sound and opens the bar for a moment (#621) | 보류 — 아이템 휠 HUD의 새 후크·복귀주소가 필요. Duo의 하단 즐겨찾기/헌터·냥터 경로와 실기 동작을 함께 검증할 별도 포트 |
| `f60c7d6` | Item bar: after a wheel notch it stays open for half a second (#621) | 보류 — 아이템 휠 HUD의 새 후크·복귀주소가 필요. Duo의 하단 즐겨찾기/헌터·냥터 경로와 실기 동작을 함께 검증할 별도 포트 |
| `2b59a10` | Menu mouse: the equipment box keeps the pointer on every slot, item box grids shipped (#610) | 보류 — GU 장비 상자별 복귀주소와 격자 표를 MHXX용으로 검증해야 함. 주 입력이 물리 패드인 Duo 우선 수정에서 제외 |
| `6f9f52a` | Game actions: Sheathe and run on one input, holding the Valor sheathe (#606) | 보류 — 바탕인 Game Actions 계층이 MHXX에 없음 |
| `e946c84` | feat: add offline developer mod reload | 보류 — 개발 중 모드 재로딩 기능. 전용 재로딩 메모리·콜백/패치 수명 관리가 MHXX에 없음 |
| `98a03a8` | Merge pull request #623 from Rikiar73574/feat/live-mod-reload | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `f39387e` | Reload mods: plugins keep all their patches, the Cheats tab follows, translations (PR 623) | 보류 — 개발 중 모드 재로딩 기능. 전용 재로딩 메모리·콜백/패치 수명 관리가 MHXX에 없음 |
| `fd62ebc` | fix: detect Forge registration callbacks by export suffix | 보류 — 개발 중 모드 재로딩 기능. 전용 재로딩 메모리·콜백/패치 수명 관리가 MHXX에 없음 |
| `8ded602` | Merge pull request #613 from spiritsu5275-afk/raise-forge-plugin-limit | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `8c6f5ea` | Forge: plugin limit 256, plugin memory counted right past module 255 (PR 613) | 보류 — 최종 256플러그인 변경은 모듈별 할당 추적/재로딩/추가 영역과 묶임. Duo는 이미 별도 46MB 플러그인 영역 사용 |
| `968e5ba` | Input: [Mouse] HybridInput, the mouse and a controller used together (#609) | 보류 — 마우스/컨트롤러 혼용 옵션. Duo 자체 터치·패드 입력 경로와 함께 검토할 편의 기능 |
| `4f60faa` | Settings menu: HybridInput is now "Allow mouse when using controller" | 보류 — 마우스/컨트롤러 혼용 옵션. Duo 자체 터치·패드 입력 경로와 함께 검토할 편의 기능 |
| `1b6152a` | Merge pull request #624 from Rikiar73574/fix/generic-reload-registrations | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `da03847` | STATUS.md: plugins exporting *_on_register need a restart to change (PR 624) | 보류 — 개발 중 모드 재로딩 기능. 전용 재로딩 메모리·콜백/패치 수명 관리가 MHXX에 없음 |
| `3fbab58` | Forge menu: Loaded Plugins lists every plugin, not only the first 16 | 보류 — Forge 메뉴 편의 기능. Duo 자체 메뉴/ImGui 미러·기존 플러그인 목록과 함께 별도로 이식 |
| `5de5f64` | Android: no more black screen while a big mod is applied, and merges on several threads | 보류 — Duo의 RomFS/아카이브 구현은 이 GU 기반과 다름. 자동 캐시 삭제는 프로세스 간 잠금·원본/모드 판정도 함께 필요. 대형 모드 준비 화면은 별도 포트 대상 |
| `1594b52` | Clarify when to reopen the Android app after a driver import (Driver Driver example) | 보류 — MHGU의 드라이버 가져오기 안내 문서. Duo는 자체 드라이버 설정/가이드를 사용 |
| `b6a9f79` | Late join: sieges and broken objects reach the newcomer | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `79f7bbe` | Autokick: walking while drinking and mid-hunt style changes | 보류 — MHXX에 없는 hitsync의 자동강퇴 판정 확장/오탐 수정 |
| `a628cf1` | fix(fsr): keep FSR textures out of protected memory | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `217e803` | fix(fsr): clear NewLocks before its first use | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `200eec0` | perf(fsr): use FFX's Lanczos table for the history | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `778053c` | fix(fsr): use AMD's FSR 3.1 texture LOD bias | 적용 — Duo 배치를 유지하며 렌더링/FSR 수정 이식 |
| `39c4017` | Recent players: the hunters met in hubs, with their friend codes, in a file | 보류 — 최근 만난 헌터/친구코드 기록 기능 추가. 현재 장애 수정과 분리 |
| `c1d8b41` | Merge pull request #629 from Maikuh/fix/fsr-static-protected-memory | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `7327e57` | Merge pull request #630 from Maikuh/feat/fsr-amd-defaults | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `6223ec2` | Merge pull request #626 from chosen-man/docs/android-zip-relaunch | 병합/문서 기록 — 해당 기능의 위 판단을 따름 |
| `ea9935e` | make test-fsr builds on Windows; notes on the FSR 3.1 fixes (PR 629, 630) | 부분 적용 — FSR 회귀 검사 두 파일 사용. 이 Mac에서는 host clang과 dead_strip으로 실행 |
| `d7afcbe` | Windows 7: folders are listed again (#628); READMEs say Windows 7 or higher | 제외 — Windows 7 폴더 열거와 문서 |
| `315fa9a` | Item bar: the wheel shows the item's icon above the hunter too (#621) | 보류 — 아이템 휠 HUD의 새 후크·복귀주소가 필요. Duo의 하단 즐겨찾기/헌터·냥터 경로와 실기 동작을 함께 검증할 별도 포트 |
| `6cc5ad6` | F10 dump: characters' colours and lights in the log (#619, #569) | 보류 — GU 캐릭터/조명 진단 주소. 관련 수정 cf12de3과 함께 이식 필요 |
| `c5250ba` | Autokick: the drinking check needs real walking steps | 보류 — MHXX에 없는 hitsync의 자동강퇴 판정 확장/오탐 수정 |
| `fc89055` | Autokick: the drinking check ends before the fastest honest drink | 보류 — MHXX에 없는 hitsync의 자동강퇴 판정 확장/오탐 수정 |
| `cf12de3` | Hunters no longer dark after an area change (#569) | 보류 — MHXX 조명 함수 4개·stage 전역·구조체 배치를 추가 확인해야 함. GU 주소 하드코딩을 그대로 적용하지 않음 |
| `ebc6354` | Dark hunters (#569): the cause noted, the log line only for the hunter's lights | 보류 — GU 캐릭터/조명 진단 주소. 관련 수정 cf12de3과 함께 이식 필요 |
| `4811de9` | Kick Player in a hunt's Start Menu, for the hub's host | 보류 — 사냥 중 강퇴 UI의 MHXX 메뉴/네트워크 후크를 검증할 별도 기능 |
| `7d08644` | Late join: monsters go for the hunter who posted the quest again | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
| `0c5d36f` | Bigger subsdk mods: up to 7.9 MB instead of 2.7 MB (#632) | 정정 — 실행 코드 변경을 문서로 잘못 분류했다. Duo 171에서 대형 subsdk용 보조 영역과 Forge 충돌 방지를 이식했다. |
| `840e356` | Late join: Ahtal-Ka seen, and no crash, for whoever joins that fight late (#634) | 보류 — 늦은 참가 기반 및 hitsync가 MHXX에 없음. GU 주소와 네트워크 상태를 그대로 가져올 수 없음 |
