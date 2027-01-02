"""Host regressions for Duo's startup, mod layout, interpreter and counter."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def section(name, start, end):
    source = (ROOT / 'runtime' / name).read_text()
    i = source.index(start)
    return source[i:source.index(end, i)]


def check(tmp, body, *args):
    src = tmp / 'check.c'
    src.write_text('''#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
''' + body)
    exe = tmp / 'check'
    subprocess.run([os.getenv('CC', 'clang'), '-std=gnu11', '-fsanitize=address,undefined',
                    '-Iruntime', str(src), '-o', str(exe)], cwd=ROOT, check=True)
    subprocess.run([exe, *args], check=True)


def startup(tmp):
    (tmp / 'exefs').mkdir()
    (tmp / 'exefs/main').write_bytes(b'NSO0' + bytes(60) + bytes.fromhex('9d4c86e6ef74504a'))
    base = tmp / 'romfs/NativeNX'
    shader = base / 'system/app_shader/AppShaderPackage.mfx'
    arc = base / 'sa/NX/root.arc'
    for path in (shader, arc):
        path.parent.mkdir(parents=True)
        path.touch()
    check(tmp, '''
#include "game/game.h"
#define DATA_FOLDER "data"
#define DATA_SUB(s) "data/" s
#define plat_count_files(x) 30000
''' + section('main.c', 'static int spelled_on_disk', '#ifdef __ANDROID__') + '''
int main(int argc, char **argv) {
    char msg[900];
    unsetenv("MHGU_ROMFS_ANY");
    assert(!game_files_problem(argv[1], msg, sizeof msg));
    assert(!rename(argv[2], argv[3]));
    assert(game_files_problem(argv[1], msg, sizeof msg) && strstr(msg, "Root.arc"));
    assert(!remove(argv[3]));
    assert(game_files_problem(argv[1], msg, sizeof msg) && strstr(msg, "root.arc"));
    setenv("MHGU_ROMFS_ANY", "1", 1);
    assert(!game_files_problem(argv[1], msg, sizeof msg));
}
''', tmp, arc, arc.with_name('Root.arc'))


def layout(tmp):
    check(tmp, section('rt.h', '#define PLUGIN_BASE', '#define FORGE_TRAMP') +
          section('loader.c', '#define SUBSDK2_BASE', 'void loader_load') + '''
static bool loader_moved(uint32_t addr, uint32_t slack, int32_t *shift) {
    *shift = 0x12c0000;
    return addr == 0x2369000;
}
''' + section('mods.c', 'static uint32_t ror32', '// and every function') + '''
int main(void) {
    assert(place_subsdk(0x2369000, 0x1000, 0x2d40000, 0x3000000) == 0x2d69000);
    assert(!place_subsdk(0x2369000, 0x700000, 0x2d40000, 0x3000000));
    uint32_t base = place_subsdk(0x2369000, 0x700000, SUBSDK2_BASE, SUBSDK2_END);
    assert(base == 0x3629000);
    assert(!place_subsdk(0x2369000, 0x800000, SUBSDK2_BASE, SUBSDK2_END));
    assert(!place_subsdk(0x2369000, UINT32_MAX, SUBSDK2_BASE, SUBSDK2_END));
    assert(loader_plugin_base(PLUGIN_BASE, 0xa00000) == PLUGIN_BASE);
    second_end = base + 0x700000;
    assert(loader_plugin_base(PLUGIN_BASE, 0x400000) == PLUGIN_BASE);
    assert(loader_plugin_base(PLUGIN_BASE, 0xa00000) == 0x3d30000);
    assert(!loader_plugin_base(PLUGIN_BASE, UINT64_MAX));
    assert(!loader_plugin_base(PLUGIN_END, 1));
    uint32_t w = 0xea000000 | ((0x2369000 - 0x800008) >> 2);
    assert(retarget(0x800000, &w) == -2);
    w = 0xea000000 | ((0x2369000 - 0x1800008) >> 2);
    assert(retarget(0x1800000, &w) == 1);
    assert(0x1800008 + ((w & 0xffffff) << 2) == base);
}
''')


def counter(tmp):
    check(tmp, '''
typedef struct { uint32_t r[16]; } Cpu;
static uint64_t fake_clock, buttons;
static unsigned selector = 1, loads, builds, done;
enum { FN_LIST_LOAD, FN_LIST_DONE, FN_CATEGORIES, FN_UI_UPDATE, BTN_L, BTN_R,
       UI_RANK_MENU = 1, UI_STAR_MENU, AREA_VILLAGE, UI_STATE };
#define LDG(x) selector
#define LD32(x) 0
#define LD8(x) UI_RANK_MENU
#define ST8(a,b) ((void)0)
#define LOG(...) ((void)0)
#define plat_now_ns() fake_clock
#define area_addr() 1
#define hub_area(x) true
#define config_live_village_in_hub() true
#define input_get(b,s) (*(b) = buttons)
#define load_village_archive(c) ((void)0)
#define as_village_menu(c,f) ((void)0)
static unsigned call1(Cpu *c, int fn, unsigned sel) {
    if (fn == FN_LIST_LOAD) loads++;
    if (fn == FN_CATEGORIES) builds++;
    return done;
}
''' + section('hle/villagehub.c', 'static bool g_village;', 'static int g_trace;') +
          section('hle/villagehub.c', 'static void list_start', '// The hooks are set') + '''
int main(void) {
    Cpu c = {0};
    buttons = 1u << BTN_L;
    ui_update(&c);
    assert(loads == 1 && g_pending);
    buttons = 0;
    fake_clock = 14999999999ull;
    ui_update(&c);
    assert(g_pending);
    fake_clock++;
    ui_update(&c);
    assert(!g_pending && g_late_selector && builds == 1);
    buttons = 1u << BTN_R;
    ui_update(&c);
    assert(loads == 1);
    buttons = 0;
    done = 1;
    ui_update(&c);
    assert(!g_late_selector && builds == 2);
    buttons = 1u << BTN_R;
    ui_update(&c);
    assert(loads == 2);
    selector++;
    ui_update(&c);
    assert(!g_pending && builds == 2);
}
''')


def replacements(tmp):
    output = subprocess.check_output([sys.executable, '-B', 'tools/interp_patches.py'], cwd=ROOT, text=True)
    rows = output.split('static const Replacement replacements[] = {')[1]
    import re
    table = re.sub(r'replace_[0-9a-f]+', 'NULL', rows)
    check(tmp, 'typedef struct { uint32_t addr, word; void *fn; } Replacement;\n'
          'static const Replacement replacements[] = {\n' + table +
          section('interp.c', 'static const Replacement *replacement_at', 'OPFN(op_replaced)') + '''
int main(void) {
    assert(!replacement_at(0,0) && !replacement_at(UINT32_MAX,0));
    for (size_t i = 0; i < sizeof replacements / sizeof *replacements; i++) {
        const Replacement *r = replacements + i;
        assert(replacement_at(r->addr, r->word) == r);
        assert(!replacement_at(r->addr, r->word ^ 1));
    }
}
''')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as d:
        for test in (startup, layout, counter, replacements):
            test(Path(d))
            print(test.__name__, 'OK')
