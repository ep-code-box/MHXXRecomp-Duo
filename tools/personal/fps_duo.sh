#!/bin/bash
# Frame rate and per-thread CPU on the Duo, for before/after comparisons of a build. Reads only (no install, no input):
# the game's own surface's present times from SurfaceFlinger (the last 128 frames, sampled every second and merged),
# and `top -H` per thread at the start and the end.
#   tools/personal/fps_duo.sh [seconds] [label]   -> local-build/perf/<time>-fps-<label>/
set -euo pipefail
cd "$(dirname "$0")/../.."
app=io.github.mhxxrecomp.app
secs=${1:-30} out=local-build/perf/$(date +%Y%m%d-%H%M%S)-fps-${2:-run}
pid=$(adb shell pidof $app) || { echo "게임이 켜져 있지 않아요"; exit 1; }
mkdir -p "$out"
layer=$(adb shell dumpsys SurfaceFlinger --list | grep -F "$app" | grep -i "SurfaceView" | grep -v -i "background\|leash" | head -1 | tr -d '\r')
[[ -n $layer ]] || { echo "게임 화면 레이어를 못 찾았어요"; adb shell dumpsys SurfaceFlinger --list | grep -F "$app" > "$out/layers.txt"; exit 1; }
echo "$layer" > "$out/layer.txt"
adb shell "top -H -b -n 1 -p $pid" > "$out/threads-start.txt"
adb shell 'cat /sys/class/kgsl/kgsl-3d0/gpuclk; for c in 0 3 7; do cat /sys/devices/system/cpu/cpu$c/cpufreq/scaling_cur_freq; done' > "$out/clocks-start.txt" || true
end=$((SECONDS + secs))
while (( SECONDS < end )); do adb shell "dumpsys SurfaceFlinger --latency '$layer'" >> "$out/latency.txt"; sleep 1; done
adb shell "top -H -b -n 1 -p $pid" > "$out/threads-end.txt"
python3 - "$out" <<'EOF'
import sys, statistics
out = sys.argv[1]
times = set()
for line in open(out + '/latency.txt'):
    p = line.split()
    if len(p) == 3 and p[1] not in ('0', '9223372036854775807'): times.add(int(p[1]))
t = sorted(times)
d = [(b - a) / 1e6 for a, b in zip(t, t[1:]) if 0 < b - a < 1e9]
if not d: print('프레임 자료 없음'); sys.exit(1)
span = (t[-1] - t[0]) / 1e9
d.sort()
p = lambda q: d[min(len(d) - 1, int(q * len(d)))]
r = (f'프레임 {len(t)}개 / {span:.1f}초 = 평균 {len(t) / span:.1f} fps\n'
     f'프레임 간격 중앙값 {statistics.median(d):.1f} ms · 95% {p(.95):.1f} ms · 99% {p(.99):.1f} ms · 최대 {d[-1]:.1f} ms\n'
     f'33 ms 넘은 프레임 {sum(x > 33.4 for x in d)}개 · 50 ms 넘은 프레임 {sum(x > 50 for x in d)}개\n')
open(out + '/summary.txt', 'w').write(r); print(r, end='')
EOF
echo "$out"
