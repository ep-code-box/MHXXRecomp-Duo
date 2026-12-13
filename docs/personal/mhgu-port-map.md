# MHGU Recomp → MHXX 주소 대응표

MHGU Recomp 커밋이 쓰는 MHGU 1.4.0 주소와 MHXX 1.5.1 주소. `tools/personal/gu_port_map.py`로 만든다(같은 커밋 목록으로 다시 돌리면 갱신).
주소는 실행 주소(main = 0x200000). "대응표" = `runtime/game/gu2xx.h`(두 게임에서 명령어가 같은 코드 범위)로 옮긴 값, "확인" = gen.py 패치의 기대 명령어까지 같음, "찾아야 함" = 공유 코드 밖(전역 변수, import, MHXX에서 바뀐 코드).

## fb4ce81 — fix: monster attack hit detection at high fps

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x367b5c` |  | `0x36514c` | word 0xe92d4ff0 | 대응표 | large monster's attacks, and each shape test under it (0x368198 sphere / 0x367b5c capsule  |
| `0x368198` |  | `0x365788` | word 0xe92d4830 | 대응표 | large monster's attacks, and each shape test under it (0x368198 sphere / 0x367b5c capsule  |
| `0x3683dc` |  | `0x3659cc` | word 0xe92d4830 | 대응표 | large monster's attacks, and each shape test under it (0x368198 sphere / 0x367b5c capsule  |
| `0x36919c` |  | `0x36678c` | word 0xe92d4830 · `A_ATKSTEP_FN_UPDATE = 0x36678c` | 포트에 있음 | An attack (the generic attack object; its update 0x36919c) has a delay (+0x5c) and then an |
| `0x36bb38` |  | `0x369128` | word 0xe92d4ff0 | 대응표 | (debug) MHGU_COLLTRACE=1: the test of an attack against a target (0x36bb38: collision syst |
| `0x47c6f8` |  | `0x47993c` | word 0xe30113cc | 대응표 | (+0x13cc bit 2 of the target: it is skipped, 0x47c6f8; the attack's +0x38: its motion valu |
| `0x19f1d44` |  | — | 데이터(전역·vtable) | 찾아야 함 |  |
| `0x2326764` | G_SYS | — | 데이터(전역·vtable) · `A_G_SYSTEM = 0x2348764` | 포트에 있음 | the system object: +0x68 the step (60 fps frames) |

## b109b1b — Critical Juncture at high fps: attack windows start where the 30 fps game's do

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x271a40` |  | `0x27096c` | word 0xe92d4ff0 | 대응표 | monster's motion update (0x271a40: position before and after, root motion; the first motio |
| `0x370968` |  | `0x36df60` | word 0xe92d41f0 | 대응표 | through 0x370968): each test with the attack's countdowns, and each hit it makes, with the |
| `0x1a85b58` |  | — | 데이터(전역·vtable) · `A_G_SPLAYER = 0x1aa6fa8` | 포트에 있음 |  |
| `0x1a8ca48` |  | — | 데이터(전역·vtable) · `A_G_GAMECONTROL = 0x1aadcf8` | 포트에 있음 |  |

## 4a6a1cb — Monsters' noticing meters at high frame rates: sleep at the nest again

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x2badac` |  | `0x2b9ae8` | word 0xe92d4ff0 · `A_HATESTEP_FN_NOTICE = 0x2b9ae8` | 포트에 있음 | - 0x2badac, the noticing meters: a meter per hunter (status +0x29c..+0x2a8) and Palico (+0 |
| `0x2bb5f0` |  | `0x2ba32c` | word 0xe92d4800 | 대응표 | whose meter passes 20000 notices that hunter (0x2bb5f0 in 0x27f0xx): it leaves what it was |
| `0x2bb828` |  | `0x2ba564` | word 0xe92d4ff0 · `A_EMTRACE_FN_HATE_RATE = 0x2ba564` | 포트에 있음 | target and so on, 0x2bb828; a Jaggi near a hunter: 3 or 4). Without this fix, scores no lo |
| `0x2bbf98` |  | `0x2bacd4` | word 0xe92d4ff0 · `A_HATESTEP_FN_HATE = 0x2bacd4` | 포트에 있음 | - 0x2bbf98, the attention scores: a score per hunter, Palico and enemy (status block *(mon |
| `0x2c5b14` |  | `0x2c4850` | word 0xe92d4ff0 | 대응표 | +0x274); the target pickers (0x2c5b14) take the highest. The rate comes from the species'  |

## 451306c — Duramboros' spin keeps its speed above 30 fps

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x10dc6a8` |  | `0x10d0f10` | word 0xe1a00004 | 대응표 | where its neighbour block 0x10dc6a8 has C / (C2 / speed) * step / 2. Both are the same at  |
| `0x10dc714` |  | `0x10d0f7c` | word 0xe1a00004 · `// (From MHGU Recomp 451306c; MHXX 1.5.1's block is the same code at 0x10d0f7c, ` | 포트에 있음 | Duramboros (em055), action 7:32 (a charge that ends in a long turn on the spot), 0x10dc714 |
| `0x10dc744` |  | `0x10d0fac` | 기대 0xee830a00 일치 · `# GU 0x10dc744)` | 포트에 있음 |  |

## e48a4a5 — Input: three-button inputs at high frame rates, with held-as-pressed mods

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x47ca38` |  | — | `# (`mov r6, r4` at the start, `ldrh r1, [sb]` where all its paths have met; GU 0` | 포트에 있음 | combowin_begin (0x47ca38) gives the code that decides (up to 0x47cc58, combowin_end puts t |
| `0x47cb44` |  | — |  | 찾아야 함 | second press and resolves what it has (0x47cb44): the third button had to come in that sam |
| `0x47cc58` |  | — |  | 찾아야 함 | combowin_begin (0x47ca38) gives the code that decides (up to 0x47cc58, combowin_end puts t |
| `0x5de064` |  | `0x5da348` | word 0xe92d48f0 | 대응표 | Inputs, for its hold-to-repeat: the pad's new-press word, 0x5de064) ended every window aft |
| `0x85f93c` | G_OPTIONS | `0x855b78` | word 0xe59f001c | 대응표 | options object *: +0x446e 0: R is the modifier button, else ZR (0x85f93c) |
| `0x1a97f78` | G_OPTIONS | — | 데이터(전역·vtable) · `G_OPTIONS = 0x1ab9218` | 포트에 있음 | options object *: +0x446e 0: R is the modifier button, else ZR (0x85f93c) |
| `0x2326764` | G_SYSTEM | — | 데이터(전역·vtable) · `A_G_SYSTEM = 0x2348764` | 포트에 있음 | engine system object *: +0x68 the frame step in 60 fps frames |

## 3df19ba — Input: no repeat for a button left over from a combo

(주소 없음: 런타임만)

## 0e4e158 — fix: camera stuck in birds eye view

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x20fc1c` |  | `0x20f448` | word 0xe92d4bf0 | 대응표 | The area loader (0x20fc1c, r0 its object, state +0xdc) and sGameControl's area bytes (+0x4 |
| `0x2162a8` |  | `0x215a98` | word 0xe590339c | 대응표 | - the stage camera stack (camera +0x490: +0x39c the views pushed, at most 9): push 0x2162a |
| `0x21635c` |  | `0x215b4c` | word 0xe590239c | 대응표 | 0x704984, scripts), pop 0x21635c; |
| `0x21b08c` |  | `0x21a87c` | word 0xe92d4070 | 대응표 | 1) it pushes the view on the stage camera's stack (0x21b08c -> 0x2162a8, count at stage ca |
| `0x21b794` |  | `0x21af84` | word 0xe92d4830 | 대응표 | state 10; when the script stops saying so, it pops one view (0x21b794 -> 0x21635c) and set |
| `0x21d4a0` |  | `0x21cc94` | word 0xe92d4ff0 | 대응표 | +0x1c owner, +0x20 frame, +0x28 last frame): play 0x21d4a0, stop 0x21d728 (owner, type) /  |
| `0x21d728` |  | `0x21cf1c` | word 0xe92d41f0 | 대응표 | +0x1c owner, +0x20 frame, +0x28 last frame): play 0x21d4a0, stop 0x21d728 (owner, type) /  |
| `0x21d900` |  | `0x21d0f4` | word 0xe92d4070 | 대응표 | +0x1c owner, +0x20 frame, +0x28 last frame): play 0x21d4a0, stop 0x21d728 (owner, type) /  |
| `0x221a90` |  | `0x221240` | word 0xe92d4070 | 대응표 | looking down at the area for the rest of the hunt). The quest camera (uQuestCamera, move 0 |
| `0x229244` |  | `0x2289f4` | word 0xe92d4830 | 대응표 | - the hunter-driven modes: +0xa98 (kind +0xa9c), +0xacc (kind +0xac8, started by 0x229f24) |
| `0x229f24` |  | `0x2296d4` | word 0xe92d4010 | 대응표 | - the hunter-driven modes: +0xa98 (kind +0xa9c), +0xacc (kind +0xac8, started by 0x229f24) |
| `0x249d94` |  | `0x248cbc` | word 0xe1a03002 | 대응표 | 0x249dcc / 0x249d94 (from their action commands, 0x29ef3c, and the cut-in sequencer 0x26f3 |
| `0x249dcc` |  | `0x248cf4` | word 0xe92d4800 | 대응표 | 0x249dcc / 0x249d94 (from their action commands, 0x29ef3c, and the cut-in sequencer 0x26f3 |
| `0x26f3a4` |  | `0x26e2d0` | word 0xe92d4070 | 대응표 | 0x249dcc / 0x249d94 (from their action commands, 0x29ef3c, and the cut-in sequencer 0x26f3 |
| `0x297ddc` |  | `0x296d08` | word 0xe92d4ff0 | 대응표 | and as in a fight there: active in the hunter's zone (+0x7420), status +0x3ab bit 4 (what  |
| `0x29ef3c` |  | `0x29dd4c` | word 0xe92d4ff0 | 대응표 | 0x249dcc / 0x249d94 (from their action commands, 0x29ef3c, and the cut-in sequencer 0x26f3 |
| `0x2a5900` |  | `0x2a463c` | word 0xe92d48f0 | 대응표 | 0x2a5900 (enemy): if the ledge of its area / sub-area (+0x1054 / +0x1063) is collapsing, i |
| `0x4a0698` |  | `0x49d5f8` | word 0xe92d4830 | 대응표 | the cut, +0xb622 the cuts left; sEnemy +0x2a1e set while one runs), the hunter through 0x4 |
| `0x5d6df0` |  | `0x5d30a8` | word 0xe92d48f0 · `# camera helper 0x5d30a8 (GU 0x5d6df0) pushes its view again every update the sc` | 포트에 있음 | The common script's camera helper 0x5d6df0 (r1: its state, s16: 0 idle, 10 showing, 100 do |
| `0x5d6e74` |  | `0x5d312c` | word 0xe5940018 · `# instruction; GU 0x5d6e74) for its end (0x5d327c, `ldrh r0, [r5]`; GU 0x5d6fc4)` | 포트에 있음 | Fix (tools/gen.py PATCHES, 0x5d6e74, the first instruction of the push): in state 10 the p |
| `0x5d6fc4` |  | `0x5d327c` | word 0xe1d500b0 · `# instruction; GU 0x5d6e74) for its end (0x5d327c, `ldrh r0, [r5]`; GU 0x5d6fc4)` | 포트에 있음 | helper goes on to its end (0x5d6fc4), as when the script asks for nothing new, so the view |
| `0x701ec0` |  | `0x6fcdc8` | word 0xe92d4070 | 대응표 | Diablos sends while it rams a ledge (cmd 0x18 to area 7 id 2: 0xf41778 -> 0x701ec0 -> the  |
| `0x703b50` |  | `0x6fea28` | bl 0x21a87c | 대응표 | - the stage camera stack (camera +0x490: +0x39c the views pushed, at most 9): push 0x2162a |
| `0x704984` |  | `0x6ff85c` | bl 0x21a87c | 대응표 | 0x704984, scripts), pop 0x21635c; |
| `0x713260` |  | `0x70e104` | word 0xe92d4ff0 | 대응표 | id +0x188, type +0x189, state +0x184 (0x713260), kind +0x185, damage +0x180 against +0x17e |
| `0x713d00` |  | `0x70eba4` | word 0xe3010054 | 대응표 | ledge's, which the type 6 ledge's cut-in asks for (0x713d00), with the hunter still where  |
| `0x714f9c` |  | `0x70fe40` | word 0xe92d4070 | 대응표 | Diablos sends while it rams a ledge (cmd 0x18 to area 7 id 2: 0xf41778 -> 0x701ec0 -> the  |
| `0x8bdfd0` |  | `0x8b2e70` | word 0xe92d4010 | 대응표 | The hunt's first area: the town's move 0x8bdfd0 (r0 the town area, +0xcc its kind: 2 depar |
| `0xf41778` |  | `0xf35fe0` | bl 0x6fcdc8 | 대응표 | Diablos sends while it rams a ledge (cmd 0x18 to area 7 id 2: 0xf41778 -> 0x701ec0 -> the  |
| `0x1a51fe0` | G_SENEMY | — | 데이터(전역·vtable) · `A_G_SENEMY = 0x1a737e0` | 포트에 있음 |  |
| `0x1a85b58` | G_SPLAYER | — | 데이터(전역·vtable) · `A_G_SPLAYER = 0x1aa6fa8` | 포트에 있음 |  |
| `0x1a8ca48` | G_GAMECONTROL | — | 데이터(전역·vtable) · `A_G_GAMECONTROL = 0x1aadcf8` | 포트에 있음 |  |
| `0x1a977a0` |  | — | 데이터(전역·vtable) | 찾아야 함 | The breakable ledges (uKowareModel; the gimmick manager *0x1a977a0 lists them at +0x21c, c |
| `0x2326764` |  | — | 데이터(전역·vtable) · `A_G_SYSTEM = 0x2348764` | 포트에 있음 |  |

## 9ecf9ea — perf: some low-hanging fruit on android

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0xa3ec90` | FN_TICK | `0xa33710` | word 0xe92d4800 | 대응표 | GetSystemTick() -> r0:r1 (the game's wrapper of nn::os::GetSystemTick) |
| `0xda5824` |  | `0xd9a23c` | word 0xe92d4ff0 · `A_EMTRACE_FN_FRAME = 0x0 (값 0: 아직 없음)` | 자리만 있음 | The limiter (main 0xda5824, in the path the frame rate target drives: runtime/hle/vi.c) ta |
| `0xda587c` | LR_START | `0xd9a294` | 복귀 주소 (bl 0xa33710) | 대응표 | the limiter's first tick read: a frame's limiter starts |
| `0xda5cf8` |  | `0xd9a710` | word 0xee3a1a48 | 대응표 | The time left in the frame, as the limiter works it out (0xda5cf8..0xda5d10): (1000 / s22) |
| `0xda5d10` |  | `0xd9a728` | word 0xeebc0ac0 | 대응표 | The time left in the frame, as the limiter works it out (0xda5cf8..0xda5d10): (1000 / s22) |
| `0xda5d28` |  | `0xd9a740` | bl 0x15e45f0 | 대응표 | at 0xda5d28); then, and at once with less than 2 ms left, it reads the tick in a loop (Get |
| `0xda5d2c` | LR_SLEEP | `0xd9a744` | 복귀 주소 (bl 0x15e45f0) | 대응표 | its sleep, with 2 ms or more left |
| `0xda5d4c` |  | `0xd9a764` | bl 0xa33710 | 대응표 | 0xda5d4c) until the frame's step is reached: 1 to 2 ms a frame of a core spent on nothing, |
| `0xda5d50` | LR_SPIN | `0xd9a768` | 복귀 주소 (bl 0xa33710) | 대응표 | its loop's tick read |
| `0x15efdb8` | FN_SLEEP | `0x15e45f0` | import 스텁 · 같은 커밋의 호출 자리가 부르는 MHXX 스텁 `0x15e45f0` (_ZN2nn2os11SleepThreadENS_8TimeSpanE) | 확인(import 심볼) | nn::os::SleepThread(TimeSpan: ns in r0:r1), main's import stub |

## 2a411a9 — Spirit Reckoning's last slash missed in front at high frame rates

(주소 없음: 런타임만)

## c6c13e9 — Pierce shots: hold the shell 2 frames on a hit at any frame rate

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x66c880` |  | `0x667714` | word 0xe92d48f0 | 대응표 | Bowgun Pierce shots at high frame rates. A bowgun shell (uShellPlw04_000; its update is vt |
| `0x1960820` | FN_W04_UPDATE | `0x19826f0` | 데이터(전역·vtable) · slot 9 후보: `0x19826f0` (GU 함수 0x66c880 = MHXX 0x667714) | 확인(vtable, 이동 +0x21ed0) | (shell): a bowgun shell's update (uShellPlw04_000, vtable 0x1960820 slot 9) |

## 90d4f91 — Bow Pierce arrows: hit spacing as at 30 fps

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x66c880` |  | `0x667714` | word 0xe92d48f0 | 대응표 | Bowguns. A bowgun shell (uShellPlw04_000; its update is vtable slot 9, 0x66c880) that hits |
| `0x67957c` |  | `0x674410` | word 0xe92d4070 | 대응표 | The Bow. Its arrows (uShellPlw10_000, update 0x67957c) don't stop on a hit. A hit sets a t |
| `0x1961870` | FN_W10_UPDATE | `0x1983740` | 데이터(전역·vtable) · slot 9 후보: `0x19826f0` (GU 함수 0x66c880 = MHXX 0x667714), `0x1983740` (GU 함수 0x67957c = MHXX 0x674410) | 확인(vtable, 이동 +0x21ed0) | (shell): a Bow arrow's update (uShellPlw10_000, vtable 0x1961870 slot 9) |

## f22f026 — Bow Pierce arrows: end the 1-frame re-arm wait as the Switch does

(주소 없음: 런타임만)

## aaddf15 — Pierce shots: hold the bowgun shell's age with it on a hit

(주소 없음: 런타임만)

## f29581c — Pierce shots: judge the critical distance at the Switch's age

(주소 없음: 런타임만)

## 9dd7909 — Plesioth's hop out of the water on the 30 fps arc at high frame rates

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x27d7c4` |  | `0x27c6f0` | word 0xed901a07 | 대응표 | gravity +0x24 = -6 a frame), each update it moves with 0x27d7c4 (pos += v t + a t^2 / 2, v |
| `0x2bf0f4` |  | `0x2bde30` | word 0xe3011428 | 대응표 | monster +0x1c) and is lifted to the ground (0x2bf0f4, where that move ends: below the grou |
| `0xb54640` |  | `0xb49058` | word 0xe92d4ff0 | 대응표 | motion set on it (0xb54640: layer, motion, flags, blend frames, start; the frame and lengt |
| `0xf69f78` |  | `0xf5e7e0` | 복귀 주소 (bl 0x27c6f0) | 대응표 | and a term, it is set there and returns 1; the hop's own code, 0xf69f78, ignores that whil |

## 207a7d5 — Seltas Queen lifted by Seltas as high as at 30 fps (#442)

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x27d718` |  | `0x27c644` | word 0xe3011428 | 대응표 | 1 here; d at status +0x20, its y 5, kept as the acceleration too) and moves once with 0x27 |
| `0x2bf178` |  | `0x2bdeb4` | word 0xe92d4830 | 대응표 | ground via 0x2bf178) started that much lower: from a pitfall trap hardly out of it, so she |
| `0x1197e28` |  | `0x118c690` | word 0xe92d4bf0 | 대응표 | She rose ~450 less over the 1.4 s lift at 240 fps, so the drop that follows (7:51, 0x1197e |
| `0x1198be4` |  | `0x118d44c` | word 0xed9f8a3a | 대응표 | out of a pitfall trap). Each update its sub-state 1 (0x1198be4) sets the velocity afresh t |
| `0x1198c44` | LR_LIFT_MOVE | `0x118d4ac` | 복귀 주소 (bl 0x27c644) | 대응표 | Seltas Queen 7:58's update, after its move |

## e2258fa — Akantor's tail swipe no longer spins at high frame rates (#442)

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x103e054` |  | `0x10328bc` | word 0xe92d4070 | 대응표 | Akantor (em033), actions 7:0 / 7:36 (the tail swipe, 0x103e054 sub-state 1): each update i |
| `0x103e0d0` |  | `0x1032938` | 기대 0xee810a00 일치 | 확인 |  |

## 1373663 — Ballista: pitch at the 30 fps speed at high frame rates, mouse aims it

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x4a07a8` |  | `0x49d708` | word 0xe92d41f0 | 대응표 | hunter's aim reader 0x4a07a8 runs with mode 2 and hands the turn to 0x4a1738: the yaw (r2) |
| `0x4a1738` |  | `0x49e698` | word 0xe92d4830 | 대응표 | hunter's aim reader 0x4a07a8 runs with mode 2 and hands the turn to 0x4a1738: the yaw (r2) |
| `0x4a1894` |  | `0x49e7f4` | word 0xee310a00 | 대응표 | stick's step s0 straight to the aim (player +0x14b8, a float -100..100, 0x4a1894 `vadd.f32 |
| `0x4d9720` |  | `0x4d6680` | word 0xe92d48f0 | 대응표 | Ballista aim at high frame rates. On a ballista (the common action 0x4d9720, its weapon-cl |
| `0x140fa1c` |  | `0x1404254` | word 0xe92d48f0 | 대응표 | Ballista aim at high frame rates. On a ballista (the common action 0x4d9720, its weapon-cl |

## 676a64b — fix: moofy carrying too fast at higher fps

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x49028c` |  | `0x48d1ec` | word 0xe92d4010 | 대응표 | comically fast; walking (no push) is right. 0x49028c is the same code with motion 0x138f,  |
| `0x490380` |  | `0x48d2e0` | word 0xeeb03a04 | 대응표 |  |
| `0x494200` |  | `0x491160` | word 0xe92d4010 | 대응표 | 0x494200, motions 0xc91 / 0xc92; held R in a village) moves the hunter by its animation, a |
| `0x494308` |  | `0x491268` | 복귀 주소 (bl 0x15e462c) | 대응표 | update the stick is held, pushes them 2.5 units along their facing (0x494308: `pos += (sin |
| `0x49430c` |  | `0x49126c` | word 0xeeb03a04 | 대응표 |  |

## 038bd40 — fix: uroktor jump attack ends too early

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0x27d718` |  | `0x27c644` | word 0xe3011428 | 대응표 | (0x27d718: pos += vel * t + acc * t^2 / 2, t = its step, monster +0x1c, 2 at 30 fps), then |
| `0x2bf5a0` |  | `0x2be2dc` | word 0xe3011428 | 대응표 | a species height (0x2bf5a0, ~150 above the ground), rising or not. At 30 fps the launch li |
| `0x13085e8` |  | `0x12fce70` | word 0xe92d4070 | 대응표 | Uroktor's leap out of the ground (ems040, action 7:44; the action's update 0x13085e8, sub- |
| `0x1308838` |  | `0x12fd0c0` | word 0xed800a05 | 대응표 | snaps from the drill into standing. The patched store (`vstr s0, [r0, #0x14]` at 0x1308838 |

## 2011885 — FixWalkCycle: fix the village walk in memory instead of a cache archive

| MHGU | 이름 | MHXX | 근거 | 상태 | 메모 |
|---|---|---|---|---|---|
| `0xd49e78` | FN_LMT_LOAD | `0xd3e890` | word 0xe92d48f0 | 대응표 | rMotionList::load(this, MtStream *) -> bool: the file at this+0x64, offsets made pointers |

