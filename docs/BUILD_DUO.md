# 레트로이드 포켓 듀오용 빌드 안내서 (처음 하는 분용)

이 포크는 **완성된 앱(APK)을 나눠 주지 않습니다.** 게임 코드가 들어가기 때문에 각자 자기 게임 파일로 직접 만들어야 해요.
어렵게 들릴 수 있지만, 아래를 **위에서부터 순서대로** 따라 하면 됩니다. 명령은 복사해서 붙여 넣기만 하면 돼요.

> 이 안내서는 **macOS(애플 실리콘 맥)**에서 실제로 끝까지 해 본 순서입니다. **윈도우와 리눅스**는 맨 아래 [윈도우·리눅스에서](#윈도우리눅스에서)에 다른 부분만 따로 적었어요.

---

## 0. 준비물 체크리스트

| 준비물 | 설명 |
|---|---|
| ☐ **게임 파일** | 본인 스위치에서 뽑은 **몬스터헌터 더블크로스 Nintendo Switch Ver. 일본판 + 1.5.1 업데이트**가 합쳐진 `exefs` 폴더와 `romfs` 폴더. 뽑는 방법은 안내하지 않습니다. |
| ☐ **한글패치** | `MHXX_NX_1.5_kor_v2.zip` (제작자가 배포하는 곳에서 받으세요) |
| ☐ **MHGU 데이터베이스** | 도감 자료용. 빌드할 때 자동으로 한 번 내려받습니다 (MIT 라이선스, 무료) |
| ☐ **레트로이드 포켓 듀오** + USB-C 케이블 | 앱 설치용 |
| ☐ **맥의 빈 공간 60GB 이상** | 게임 파일, 빌드 도구, 빌드 결과물 |
| ☐ **시간 1~2시간** | 처음 한 번만. 대부분 기다리는 시간이에요 |

> ⚠️ 게임 파일, 한글패치, 만든 APK, 도감 자료(`dex_*.json`)는 **절대 남에게 나눠 주지 마세요.**

---

## 1. 도구 설치 (처음 한 번만)

### 1-1. 터미널 열기
`Command(⌘) + Space` → `터미널` 입력 → Enter. 앞으로 나오는 명령은 모두 이 창에 붙여 넣고 Enter를 누르면 됩니다.

### 1-2. 맥 개발 도구
```bash
xcode-select --install
```
창이 뜨면 **설치**를 누르세요. "이미 설치되어 있다"는 말이 나오면 그냥 넘어가면 됩니다.

### 1-3. Android Studio와 SDK
1. [Android Studio](https://developer.android.com/studio)를 받아 설치하고 한 번 실행합니다. 처음 나오는 설정 마법사는 **기본값(Standard)**으로 끝까지 진행하세요.
2. 시작 화면에서 **More Actions → SDK Manager**를 엽니다.
3. **SDK Platforms** 탭에서 **Android 16 (API 36)**에 체크.
4. **SDK Tools** 탭 오른쪽 아래 **Show Package Details**를 켜고 아래에 체크:
   - **Android SDK Build-Tools** → `35.0.0`
   - **NDK (Side by side)** → `28.2.13676358` (28로 시작하는 것)
   - **CMake** → `3.22.1`
   - **Android SDK Platform-Tools**
5. **Apply**를 눌러 설치합니다.

> 여기까지 하면 Java(JDK)도 Android Studio 안에 같이 들어 있어서 따로 설치할 필요가 없어요.

### 1-4. 소스 받기
```bash
cd ~
git clone https://github.com/ep-code-box/MHXXRecomp-Duo.git
cd MHXXRecomp-Duo
```

### 1-5. 파이썬 준비
```bash
python3 -m venv tools/venv
tools/venv/bin/pip install -r tools/requirements.txt pillow
```

---

## 2. 게임 파일 넣기

`MHXXRecomp-Duo` 폴더 안에 `game` 폴더를 만들고, 그 안에 `exefs`와 `romfs`를 넣으세요. 이렇게 되면 맞아요.

```
MHXXRecomp-Duo/
└─ game/
   ├─ exefs/
   └─ romfs/
```

한글패치 `MHXX_NX_1.5_kor_v2.zip`은 **같은 `game` 폴더 안에 푸세요.** 그러면 이렇게 돼요.

```
MHXXRecomp-Duo/
└─ game/
   ├─ exefs/
   ├─ romfs/
   └─ 0100C3800049C000/
      └─ romfs/        ← 한글패치
```

다른 곳에 풀었다면 4-3에서 앱을 빌드할 때 `KOR_PATCH=그_romfs_경로`를 붙이면 돼요.

---

## 4. 빌드하기

### 4-1. 빌드에 쓸 경로 알려 주기
터미널을 새로 열 때마다 이 세 줄을 먼저 붙여 넣으세요.

```bash
cd ~/MHXXRecomp-Duo
export ANDROID_HOME="$HOME/Library/Android/sdk"
export JAVA_HOME="/Applications/Android Studio.app/Contents/jbr/Contents/Home"
```

### 4-2. 게임 코드 변환 (처음 한 번, 오래 걸려요)
```bash
make gen GAME=game PY=tools/venv/bin/python
```
게임 코드를 다시 컴파일할 수 있게 바꿉니다. 맥 성능에 따라 **수십 분** 걸릴 수 있어요. 끝날 때까지 터미널을 닫지 마세요.

### 4-3. 앱 만들기
```bash
make PLATFORM=android ABI=arm64-v8a DEVICE=duo -j8
```
처음에는 꽤 걸려요. 마지막 줄에 `apk: build-android/mhgurecomp.apk` 가 나오면 완성입니다.

아래 화면 도감 자료도 이때 **알아서 만들어져요.** 처음 한 번은 게임 파일과 한글패치에서 자료를 뽑고, 채집·출현 자료용
MHGU 데이터베이스(`mhgu.db`, MIT)를 한 번 내려받습니다. 업데이트로 자료 만드는 도구가 바뀌면 다음 빌드 때 다시 만들어요.
만든 자료는 내 게임 파일에서 나온 것이니 올리거나 나누지 마세요.

- `DEVICE`: **내 기기에 맞춘 최적화**예요. 기기의 CPU가 아는 명령어만 써서 게임 코드를 더 빠르게 만들어요.

  | 기기 | `DEVICE=` | 처음 렌더 해상도 |
  |---|---|---|
  | 레트로이드 포켓 듀오 | `duo` (실기 확인) | 1280×720 (마을 58~59fps, 실측) |
  | 레트로이드 포켓 듀오 라이트 | `duo-lite` | 960×540 (추정) |
  | AYN Thor 베이스 / 프로 / 맥스 | `thor` (`thor-base`, `thor-pro`, `thor-max`도 같음) | Auto = 1920×1080 (추정) |
  | AYN Thor 라이트 | `thor-lite` | 1280×720 (추정) |
  | 그 밖의 기기, 또는 위 설정으로 켜자마자 꺼질 때 | `DEVICE=` 빼고 빌드 | Auto |

  "처음 렌더 해상도"는 앱을 **처음 설치할 때** 들어가는 값이에요. 60fps 근처가 나오도록 골랐고, 아래 [화면이 느리거나 흐릴 때](#화면이-느리거나-흐릴-때)대로 언제든 바꿀 수 있어요.

  듀오 외에는 실기에서 돌려 보지 못했어요. 결과를 [Issues](https://github.com/ep-code-box/MHXXRecomp-Duo/issues)로 알려 주세요.
- `VERSION`: 화면에 보이는 버전. 포크라는 걸 알 수 있게 `-duo`가 붙어요. 빼고 `make`만 해도 기본값이 `0.11.2-duo.167`예요.
- `NET_VERSION`: 멀티 상대(PC 등)와 **똑같아야** 하는 원작 버전. 빼도 기본값이 `0.11.2`이에요.

---

## 5. 듀오에 설치하기

### 5-1. 듀오에서 USB 디버깅 켜기 (처음 한 번)
1. 설정 → **휴대전화 정보(태블릿 정보)** → **빌드 번호**를 7번 연속 누르기 → "개발자가 되었습니다"
2. 설정 → 시스템 → **개발자 옵션** → **USB 디버깅** 켜기
3. 케이블로 맥과 연결 → 듀오 화면에 뜨는 **"USB 디버깅을 허용하시겠습니까?"**에서 허용

### 5-2. 앱 설치
```bash
"$ANDROID_HOME/platform-tools/adb" install -r build-android/mhgurecomp.apk
```
`Success`가 나오면 설치 완료예요.

### 5-3. 게임 파일과 한글패치 넣기 (처음 한 번)
앱을 **한 번 실행했다가 닫으세요**(앱 폴더가 만들어져요). 그다음:

```bash
A="$ANDROID_HOME/platform-tools/adb"
D=/sdcard/Android/data/io.github.mhxxrecomp.app/files
"$A" push game/exefs game/romfs $D/data/
"$A" shell mkdir -p $D/mods/MHXX_NX_1.5_kor_v2/0100C3800049C000
"$A" push 패치_romfs_경로 $D/mods/MHXX_NX_1.5_kor_v2/0100C3800049C000/
```
게임 파일이 커서 **몇 분** 걸려요. 끝나면 앱을 다시 켜면 됩니다.

> 앱을 처음 설치하는 기기라면 `/sdcard/MHXXRecomp/` 아래에 `data/`(exefs, romfs)와 `mods/`(한글패치)를 두고 앱을 켜도 됩니다. **모든 파일 접근**을 허용하면 복사 없이 그대로 씁니다.
>
> 케이블 없이 하고 싶으면: 게임 폴더를 듀오에 복사한 뒤 앱의 **게임 파일 가져오기**에서 고르고,
> 한글패치는 설정(− 와 + 동시에) → **안드로이드** → **모드 가져오기**에서 zip을 고르면 됩니다.

### 5-4. 다음에 업데이트할 때
기존 게임과 한글패치 준비 방식은 같습니다. **소스를 내려받는 것만으로 설치된 앱은 바뀌지 않습니다.** 소스 갱신 → APK 빌드 → 덮어 설치가 모두 필요합니다. 먼저 게임 안에서 저장하고 종료하세요.

```bash
# 4-1의 JAVA_HOME·ANDROID_HOME을 먼저 설정한 뒤, 기존 저장소에서 실행
 git branch --show-current
 git remote -v
 git switch duo
 git pull --ff-only
 git log -1 --oneline
 make PLATFORM=android ABI=arm64-v8a DEVICE=duo -j8
```

공유 저장소는 `ep-code-box/MHXXRecomp-Duo`, 기본 브랜치는 `duo`입니다. 최신 UI가 처음 반영된 커밋은 `3ad2e6e`입니다. 다음 명령이 성공하면 그 변경을 포함합니다.

```bash
git merge-base --is-ancestor 3ad2e6e HEAD
```

빌드 마지막 줄의 `apk: build-android/mhgurecomp.apk`를 확인한 뒤 **이번에 만든 그 파일**을 5-2 방법으로 덮어 설치하세요. 다른 폴더에 복사해 둔 예전 APK를 설치하지 않도록 주의하세요. 설치 명령의 성공 결과도 확인해야 합니다.

현재 기본 표시 버전은 `0.11.2-duo.167`입니다. 이전의 `0.11.1-duo` 표시는 최신 빌드인지 구분하기 어려웠습니다. 빌드 명령에서 `VERSION`을 따로 지정했다면 그 값이 표시됩니다. `NET_VERSION`은 별개이며 기본값은 원작과 같은 `0.11.2`입니다.

**앱을 지우지 말고 덮어 설치하세요.** 지우면 게임 파일과 세이브가 같이 지워집니다. `INSTALL_FAILED_VERSION_DOWNGRADE`나 서명 불일치가 나오면 설치가 완료된 것이 아닙니다. 재설치로 데이터를 지우지 말고 오류 문구와 기존 앱 버전을 함께 제보해 주세요.

#### 하단 UI 그림은 APK 안에 들어갑니다 (duo.134부터)

**duo.135 이상으로 빌드하세요.** duo.134의 최초 PNG 추출기는 마지막 IEND 청크의 CRC를 잘못 써서 안드로이드에서 그림을 읽지 못했습니다. 현재 추출기와 PNG 검증을 수정했습니다. 별도 테스트 앱에서 게임 데이터 없이 이미지 8종과 실제 APK 로더·창 렌더러의 동작을 확인했습니다.

빌드할 때 본인 게임·한글패치의 `resident.arc`에서 하단용 이미지 8종과 아이템 아이콘 표를 추출해 `assets/companion_ui/`에 넣습니다. 원본에 없는 패치 멤버는 원본 게임에서 보완합니다. 이름판·창 테두리·리본·배경·아이템·수기·몬스터 아이콘은 APK 자산을 읽으므로 게임 파일 로딩을 기다려 기본 모양에 머물지 않습니다. 장비명 등 게임에 따라 달라지는 텍스트·진행 정보는 기존 방식대로 읽습니다.

생성 도구가 필수 이미지 누락·잘못된 크기·추출 오류를 발견하면 APK 빌드를 중단합니다. 원작 그림은 저장소에 올리지 않으며 `android/generated/`는 Git에서 제외합니다. 만든 APK도 게임에서 추출한 자료를 포함하므로 공유하지 마세요. 그림만 따로 기기에 옮길 필요는 없습니다. 게임·패치를 교체해 UI 이미지까지 바꾸려면 그 파일을 사용해 APK를 다시 빌드합니다.

- 새 배치는 양옆 즐겨찾기 네 줄·중앙 정사각형 지도·오른쪽 수기 세 칸입니다. 배치부터 예전이면 브랜치·커밋·APK 경로·설치 성공 여부를 먼저 확인하세요.
- 빌드한 APK에 하단 자산이 들어 있는지 다음 명령으로 확인할 수 있습니다. PNG 8개, `items.bin`, `manifest.json`이 나와야 합니다.

```bash
unzip -l build-android/mhgurecomp.apk 'assets/companion_ui/*'
```

- 자산을 포함한 APK인데 표시되지 않는다면 버전·화면과 함께 제보해 주세요. 아래 명령은 읽기 전용 오류 확인입니다.

```bash
adb logcat -d | rg 'MHXXDex|packaged UI'
```

로그에는 개인 경로가 포함될 수 있으므로 공유 전에 확인하세요. `rg`가 없다면 로그를 파일로 저장한 뒤 같은 문구를 검색해도 됩니다. 원인을 확인하지 않은 채 게임 파일·세이브를 삭제하거나 설치를 초기화할 필요는 없습니다.

---

## 6. 듀오 설정 (권장)

| 설정 | 어디서 | 왜 |
|---|---|---|
| **컨트롤러 스타일 → 엑스박스 스타일** | 레트로이드 설정 → 컨트롤러 | 버튼 위치가 엇갈려 인식되는 문제 해결 |
| 게임 버튼 그림 | 게임 설정(− 와 + 동시에) → 조작 → 게임 버튼 표시 | 원하는 버튼 그림(Switch/Xbox/PlayStation) |
| **초점 모드 → 위쪽 화면에 잠금** | 듀얼 스크린 도우미 → 초점 모드 | 위 화면 둘레의 초록 테두리가 거슬릴 때 |

아래 화면 도감은 **터치**로 쓰고, 게임패드는 계속 위 게임을 조작합니다.

---

## 화면이 느리거나 흐릴 때

렌더 해상도(게임 안에서 그리는 크기)로 속도와 선명함을 맞바꿀 수 있어요. 화면 출력 크기는 그대로예요.

1. 게임 중 **− 와 + 를 동시에** 눌러 설정을 엽니다.
2. **화면** 탭 → **렌더 해상도**를 고르고 저장합니다.

| 렌더 해상도 | 듀오 마을 실측 | 느낌 |
|---|---|---|
| Auto (1920×1080) | 34~36fps | 가장 선명, 느림 |
| 1600×900 | 46fps | 중간 |
| 1280×720 | 58~59fps | 부드러움 (듀오 기본) |

- 설정이 꼬이면 앱 폴더의 `mhgurecomp.ini`를 지우면 처음 값으로 돌아가요(세이브는 그대로).
- 다른 기기 값(듀오 라이트, Thor)은 **추정**이에요. 써 보니 더 높여도 60이 나온다거나, 너무 느리다면 [Issues](https://github.com/ep-code-box/MHXXRecomp-Duo/issues)에 **기기 이름, 렌더 해상도, 장소(마을/사냥), FPS**를 남겨 주세요. 실측값으로 프리셋을 바꿔 둘게요.
- FPS는 설정 → **FPS 표시**를 켜면 화면 왼쪽 위에 나와요.

## 7. 안 될 때

| 증상 | 해결 |
|---|---|
| `make: command not found` | 1-2단계(`xcode-select --install`)를 다시 하세요. |
| `no Android NDK in ...` | 1-3단계에서 **NDK (Side by side)**를 설치했는지, 4-1의 `ANDROID_HOME`을 넣었는지 확인. |
| `No module named PIL` | 1-5의 파이썬 준비(`tools/venv`)를 했는지 확인. |
| `adb: no devices` | 케이블 연결, USB 디버깅 켜기, 듀오 화면의 허용 창을 확인. |
| `INSTALL_FAILED_UPDATE_INCOMPATIBLE` | 다른 컴퓨터에서 만든 앱이 깔려 있는 경우예요. **세이브를 먼저 백업**한 뒤 지우고 다시 설치하세요. |
| 앱이 "게임 파일이 없다"고 함 | 5-3에서 `data/exefs`, `data/romfs`가 제자리에 들어갔는지 확인. |
| 도감이 비어 있거나 지도가 없음 | `android/res/raw/dex_equipment.json`을 지우고 4-3, 5-2로 다시 빌드·설치. |
| PC 친구와 멀티가 안 됨 | 양쪽 `NET_VERSION`(원작 버전)과 **매칭 키**가 같은지 확인. 메뉴는 "근처의 친구와 놀기(로컬 플레이)". |

이 포크의 문제는 **원작 저장소가 아니라** [이 포크의 Issues](https://github.com/ep-code-box/MHXXRecomp-Duo/issues)에 남겨 주세요.
게임 파일, 한글패치, 세이브, 도감 자료는 첨부하지 마세요.

---

## 윈도우·리눅스에서

위 안내서는 맥 기준이에요. **빌드 명령(`make ...`)과 설치 명령은 운영체제와 상관없이 같고**, 도구를 설치하는 1단계와 경로만 달라요.
이 두 환경은 이 포크의 도감 자료 만들기까지 처음부터 끝까지는 **시험해 보지 못했어요.** 원작의 안드로이드 빌드는 윈도우에서 만들어 왔고
`make`가 두 환경의 SDK 폴더를 알아서 찾지만, 막히면 [Issues](https://github.com/ep-code-box/MHXXRecomp-Duo/issues)로 알려 주세요.

| 단계 | 맥 (위 안내서) | 윈도우 | 리눅스 |
|---|---|---|---|
| 1-1, 1-2 터미널·개발 도구 | `xcode-select --install` | [MSYS2](https://www.msys2.org/) 설치 후 **MSYS2 UCRT64** 창을 터미널로 씀 | 배포판의 터미널 |
| 1-2 필요한 프로그램 | 위 단계에 포함 | 아래 ①의 `pacman` 한 줄 | 아래 ②의 `apt` 한 줄 (다른 배포판은 같은 이름의 패키지) |
| 1-3 Android SDK | Android Studio의 SDK Manager | 같음. SDK를 `C:\Android\Sdk`에 두면 따로 알려 줄 필요가 없음 | 같음 (`~/Android/Sdk`) |
| JDK 21 | Android Studio에 들어 있음 | `C:\Android\jdk-21`에 두면 자동. 다른 곳이면 `JAVA_HOME` | Android Studio의 `jbr` 폴더 또는 `openjdk-21-jdk`. `JAVA_HOME` 지정 |
| 1-5 파이썬 | `tools/venv/bin/pip` | `py -3 -m venv tools\venv` 후 `tools\venv\Scripts\python.exe -m pip install -r tools\requirements.txt pillow` | 맥과 같음 |
| 4-1 경로 | `ANDROID_HOME`, `JAVA_HOME` | MSYS2 창에서 `export ANDROID_HOME=/c/Android/Sdk` 등 | `export ANDROID_HOME=$HOME/Android/Sdk` 등 |
| 4-2 `make gen`의 `PY=` | `tools/venv/bin/python` | 생략(`make`가 `tools/venv/Scripts/python.exe`를 찾음) | `tools/venv/bin/python` |
| 5 `adb` | `$ANDROID_HOME/platform-tools/adb` | 같은 폴더의 `adb.exe`. `adb push` 앞에 `MSYS_NO_PATHCONV=1`을 붙이고 PC 쪽 경로는 `C:/...`로 씀 | `$ANDROID_HOME/platform-tools/adb`. USB 접근은 배포판의 udev 설정이 필요할 수 있음 |

① 윈도우 (MSYS2 UCRT64 창):
```bash
pacman -S --needed make git diffutils curl unzip \
  mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-zlib mingw-w64-ucrt-x86_64-python
```
② 리눅스 (Debian·Ubuntu 계열):
```bash
sudo apt install git make clang lld zlib1g-dev python3 python3-venv curl unzip
```

게임 파일은 `game/`에 두고(2단계), 한글패치는 그 안에 풉니다. 이후 4-2, 4-3, 5단계의 `make`와 `adb` 명령을 같은 순서로 하면 됩니다.
윈도우의 PC판 빌드는 원작의 [BUILD.md](BUILD.md)를, 안드로이드 빌드의 내부는 [안드로이드 빌드 메모](research/android.md)를 보세요.

> 두 화면이 아닌 기기에서는 L3+R3로 도감을 게임 위에 띄웁니다(기본 빌드에 들어 있음). 보조 화면을 쓰지 않으려면 `SINGLE_SCREEN=1`로 빌드하세요. 자세한 것은 [사용 설명서](DUO_GUIDE.md#l3r3-도감을-게임-위에-띄우기).
