"""Run exec.c's actual pipeline table beyond its former 8192-entry limit, without Vulkan."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / 'runtime/nvn/vulkan/exec.c').read_text()
hash_start = src.index('static uint64_t hash_words(')
hash_end = src.index('\n}\n', hash_start) + 3
table_start = src.index('typedef struct { uint64_t key; Pipe *pipe; } PipeEnt;')
table_end = src.index('// ---- pipeline cache', table_start)
program = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef struct { uint64_t id; } PipeKey;
typedef struct { PipeKey k; } Pipe;
static bool fail_alloc;
static void *test_calloc(size_t n, size_t sz) { return fail_alloc ? NULL : calloc(n, sz); }
#define calloc test_calloc
'''+src[hash_start:hash_end]+src[table_start:table_end]+r'''
int main(void) {
    bool created = true;
    PipeKey key = {1};
    fail_alloc = true;
    assert(!pipe_slot(&key, &created) && !created && !pipe_n); // first allocation fails safely
    fail_alloc = false;
    Pipe *saved[20000];
    for (uint64_t i = 0; i < 20000; i++) {
        key.id = i + 1;
        saved[i] = pipe_slot(&key, &created);
        assert(saved[i] && created && saved[i]->k.id == i + 1);
    }
    assert(pipe_n == 20000 && pipe_cap >= 40000);
    for (uint64_t i = 0; i < 20000; i++) {
        key.id = i + 1;
        assert(pipe_slot(&key, &created) == saved[i] && !created); // stable after each rehash
    }
    fail_alloc = true;
    key.id = 30000;
    uint32_t before = pipe_n;
    assert(!pipe_slot(&key, &created) && !created && pipe_n == before);
    fail_alloc = false;
    // Refuse growth while half full: old entries and the remaining empty slots still work.
    while (pipe_n < pipe_cap / 2) {
        key.id++;
        assert(pipe_slot(&key, &created) && created);
    }
    fail_alloc = true;
    key.id = 1;
    assert(pipe_slot(&key, &created) == saved[0] && !created);
    fail_alloc = false;
    for (uint32_t i = 0; i < pipe_cap; i++) free(pipe_tab[i].pipe);
    free(pipe_tab);
}
'''
with tempfile.TemporaryDirectory(prefix='duo-pipeline-') as tmp:
    path = Path(tmp)
    (path / 'test.c').write_text(program)
    subprocess.run([os.environ.get('CC', 'clang'), '-std=c11', '-O1', '-g',
                    '-fsanitize=address,undefined', str(path / 'test.c'), '-o', str(path / 'test')], check=True)
    subprocess.run([str(path / 'test')], check=True)
print('pipeline table: 20,000 entries, rehash, duplicate lookup and allocation failure OK')
