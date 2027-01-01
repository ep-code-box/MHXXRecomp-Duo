// Real release parser, notification state and Duo ordering; no network or game assets.
#include "../runtime/updatecheck.c"
#include <assert.h>
const char *g_build_version = "0.11.3-duo.169";
static const char *fixture;
static int status = 200;
static bool enabled = true;
bool config_update_notice(void) { return enabled; }
void rt_log(const char *fmt, ...) { (void)fmt; }
bool http_get(const char *url, const char *accept, const char *etag, int timeout, HttpSink sink, void *ctx, HttpResult *r) {
    assert(strstr(url,"ep-code-box/MHXXRecomp-Duo/releases/latest"));
    assert(timeout == 5);
    r->status = status;
    return sink(ctx,fixture,strlen(fixture));
}
int main(void) {
    assert(update_version_newer("0.11.3-duo.170",g_build_version));
    assert(update_version_newer("0.11.4-duo.1",g_build_version));
    assert(!update_version_newer("0.11.3-duo.169",g_build_version));
    assert(!update_version_newer("0.11.3-duo.168",g_build_version));
    assert(!update_version_newer("0.11.2-duo.9999",g_build_version));
    assert(!update_version_newer("0.11.3",g_build_version));
    assert(!update_version_newer("0.11.4-rc1",g_build_version));
    assert(!update_version_newer("unknown",g_build_version));
    assert(!update_version_newer("99999999999999999",g_build_version));
    g_lock=SDL_CreateMutex();assert(g_lock);SDL_GetTicksNS();SDL_Delay(2);
    fixture="{\"tag_name\":\"0.11.3-duo.170\",\"draft\":true}";check();assert(!g_since);
    fixture="{\"tag_name\":\"0.11.3-duo.170\",\"prerelease\":true}";check();assert(!g_since);
    fixture="not JSON";check();assert(!g_since);
    fixture="{\"tag_name\":\"0.11.3-duo.170\",\"draft\":false,\"prerelease\":false}";status=403;check();assert(!g_since);
    status=200;check();assert(g_since && !strcmp(g_latest,"0.11.3-duo.170"));
    uint64_t since=g_since;check();assert(g_since==since);
    char v[64];float age;
    assert(update_notice(since+1000000000ull,v,sizeof v,&age) && age==1 && !strcmp(v,g_latest));
    assert(!update_notice(since+SHOW_NS,v,sizeof v,&age));
    enabled=false;assert(!update_notice(since,v,sizeof v,&age));
    SDL_DestroyMutex(g_lock);
    puts("PASS: Duo release ordering, drafts/prereleases/errors, duplicate notice, expiry and opt-out");
}
