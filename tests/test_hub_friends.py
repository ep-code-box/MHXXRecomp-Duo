"""Run the real friend-card handlers against a small simulated LDN hub."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'runtime/net/ldn.c').read_text()
handlers = source[source.index('// Only the optional auxiliary stream'):source.index('// ---- MHGU_LDN_LAG=')]
stub = r'''
#include "net/hub_friends.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
enum { MAX_NODES=2, NI_NODE_MAX=16, NI_SESSION_ID=0, NODE_CONNECTED=4,
       NODE_IP=0, NODE_MAC=5, NODE_NAME=11 };
static struct { pthread_mutex_t mu; uint32_t own_ip; uint8_t info[128]; } L =
    { PTHREAD_MUTEX_INITIALIZER, 1 };
static bool sharing, online = true;
static int sent;
static uint64_t now = 1;
static uint64_t plat_now_ns(void) { return now; }
static bool ldn_net_up(void) { return online; }
static uint32_t ldn_own_ip(void) { return L.own_ip; }
static uint8_t *node_at(uint8_t *p, int i) { return p+20+i*48; }
static void rand_bytes(uint8_t *p,int n) { memset(p,31,n); }
static uint32_t rd32(const uint8_t *p) { uint32_t x; memcpy(&x,p,4); return x; }
static void wr32(uint8_t *p,uint32_t x) { memcpy(p,&x,4); }
static bool config_live_friend_code(char *p) { strcpy(p,"ZZZZZZZZZZZZZZZZ"); return sharing; }
static void ldn_send_aux(uint8_t *p,int n) {
    assert(sharing && online && hub_card_ok(p,n) && rd32(p+4)==1); sent++;
}
'''
test = r'''
int main(void) {
    char code[17];
    hub_new_code(code);
    assert(!strcmp(code,"ZZZZZZZZZZZZZZZZ"));
    assert(hub_normalize("oill-abcd-1234-5678",code) && !strcmp(code,"0111ABCD12345678"));
    assert(!hub_normalize("U111ABCD12345678",code));
    HubFriend out[HUB_RECENT];
    uint8_t *nd=node_at(L.info,0);
    L.info[NI_NODE_MAX]=1; nd[NODE_CONNECTED]=1; wr32(nd,2);
    strcpy((char*)nd+NODE_NAME,"A\nB");
    uint8_t msg[24]={HUB_CARD_MAGIC,'X','F',1};
    wr32(msg+4,2); memset(msg+8,'1',16);
    hub_friends_tick(); hub_receive(msg,24);
    assert(!sent && !nvisits);
    sharing=true; now+=3000000000ull; hub_friends_tick(); hub_friends_tick();
    assert(sent==1);
    hub_receive(msg,23); msg[8]=0; hub_receive(msg,24);
    memset(msg+8,'Z',16); hub_receive(msg,24);
    memset(msg+8,'1',16); wr32(msg+4,3); hub_receive(msg,24);
    assert(!nvisits);
    wr32(msg+4,2); hub_receive(msg,24); hub_receive(msg,24);
    assert(hub_friends_list(out)==1 && out[0].present && !strcmp(out[0].name,"A B"));
    nd[NODE_MAC]++; hub_friends_list(out); assert(!out[0].present); nd[NODE_MAC]--;
    L.info[0]++; hub_friends_list(out); assert(!out[0].present); L.info[0]--;
    now+=15000000000ull; hub_friends_list(out); assert(!out[0].present);
    for (int i=0;i<50;i++) {
        snprintf(code,sizeof code,"%016d",i); memcpy(msg+8,code,16);
        hub_receive(msg,24);
    }
    assert(hub_friends_list(out)==32 && !strcmp(out[0].code,code));
    memcpy(msg+8,out[20].code,16); hub_receive(msg,24);
    assert(hub_friends_list(out)==32 && !memcmp(out[0].code,msg+8,16));
    online=false; hub_friends_tick(); assert(sent==1);
    sharing=false; now+=3000000000ull; hub_friends_tick();
    assert(!hub_friends_list(out) && !nvisits);
    puts("Friend cards OK");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'friends'
    subprocess.run(['cc', '-x', 'c', '-I', str(root / 'runtime'), '-pthread',
                    '-fsanitize=address,undefined', '-', '-o', str(exe)],
                   input=stub + handlers + test, text=True, check=True)
    subprocess.run([exe], check=True)
