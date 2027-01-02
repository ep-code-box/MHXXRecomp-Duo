// Exercise the production client and host controls without a game or public server.
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h>
#include "config.h"
#include "net/hub_friends.h"

enum { ST_AP_CREATED=3, MAX_NODES=8, NODE_NAME=12, NI_SESSION_ID=16,
       NI_ACCEPT_POLICY=98, DR_REJECTED=4, F_DESTROY=3, LOBBY_NAME=256,
       LOBBY_PORT=39510, LOBBY_HEADER=40, MAX_FRAME=65536, S_PRESENCE=7, S_FRIENDS=21 };
typedef struct { bool alive,removed; uint32_t ip,token; int s; } Link;
static struct { pthread_mutex_t mu; int state,accept_policy; uint8_t info[1152];
    bool duo_locked; Link nodes[8]; } L={.mu=PTHREAD_MUTEX_INITIALIZER};
static bool ldn_crossplay(void) { return false; }
static int pushed, removed, notices, sent, mode;
static uint64_t now=10000000000ull;
static FriendSettings cfg={.code="AAAAAAAAAAAAAAAA",.list="BBBBBBBBBBBBBBBB"};
static bool consent=true;
static bool config_ok(FriendSettings *p){ *p=cfg; return consent; }
bool config_live_presence(FriendSettings *p){return config_ok(p);}
int config_language(void){return 0;}
static const char *settings_text(int l,const char *s){return s;}
static void overlay_notice(const char *a,const char *b){notices++;}
static uint64_t plat_now_ns(void){return now;}
static void push_info_locked(int i){pushed++;}
static uint8_t *node_at(uint8_t *p,int i){return p+104+64*i;}
static void link_send(Link *l,int t,void *data,int n,void *extra,int x){
    assert(t==F_DESTROY && l==&L.nodes[1]);removed++;
}
static int fake_shutdown(int s,int k){assert(s==9&&k==0);return 0;}
#define shutdown fake_shutdown
typedef int hsock;
#define BADSOCK -1
static void hnet_init(void){}
static bool lobby_server_of(const char *s,char *out){strcpy(out,"test");return true;}
static bool resolve_host(const char *s,int p,struct sockaddr_in *a){return true;}
static int connect_to(struct sockaddr_in *a,int ms){return 1;}
static void hset_timeout(int s,int ms){}
static void hclose(int s){}
static void lobby_header(uint8_t *h,const char *key){}
static uint64_t rd64(const uint8_t *p){uint64_t v; memcpy(&v,p,8); return v;}
static bool frame_send(int s,int type,uint8_t *p,int n,void *extra,int k){
    assert(type==7 && n==106 && p[40]==1+cfg.requests && p[41]==1);
    assert(!memcmp(p+42,cfg.code,16) && !memcmp(p+90,cfg.list,16));
    if (mode==3) assert(!memcmp(p+74,cfg.list,16) && p[58]==8);
    sent++; return true;
}
static int frame_recv(int s,uint8_t *t,uint8_t *p){
    *t=21; p[0]=1; p[1]=1; p[2]=mode==2 ? 4 : 7;
    uint64_t id=51;memcpy(p+3,&id,8);
    if(cfg.requests){
        p[0]=2; p[11]=1;
        memcpy(p+12, mode==5 ? cfg.code : "CCCCCCCCCCCCCCCC", 16);
        return mode==6 ? 27 : 28;
    }
    return mode==1 ? -1 : 11;
}
#include "../runtime/net/duo_lobby.inc"
static void poll_now(void){
    DuoQuery *q=calloc(1,sizeof *q);
    q->settings=duo.settings=cfg;
    if(mode==3){q->session[0]=duo.session[0]=8;memcpy(q->invite,cfg.list,17);}
    duo_worker(q);
}
int main(void) {
    DuoLobby v;
    consent=false;poll_now();assert(!sent);
    consent=true;
    for(mode=1;mode<=2;++mode){poll_now();duo_lobby_status(&v);assert(v.status==DUO_UNAVAILABLE&&!v.count);}
    mode=0;poll_now();poll_now();duo_lobby_status(&v);
    assert(v.count==1&&v.peers[0].invited&&notices==1);
    duo_friend_action(cfg.list,false);assert(duo_search()==51);
    duo_friend_action(cfg.list,false);assert(!duo_search());
    duo_friend_action(cfg.list,false);now+=35000000000ull;assert(!duo_search());
    cfg.requests=true;
    mode=4;poll_now();duo_lobby_status(&v);
    assert(v.pending==1 && !strcmp(v.requests[0],"CCCCCCCCCCCCCCCC"));
    for(mode=5;mode<=6;mode++){poll_now();duo_lobby_status(&v);assert(v.status==DUO_UNAVAILABLE&&!v.pending);}
    cfg.requests=false;
    L.state=ST_AP_CREATED;L.info[16]=8;L.accept_policy=2;
    L.nodes[1]=(Link){true,false,2,3,9};
    mode=3;poll_now();duo_friend_action(cfg.list,true);duo_lobby_status(&v);
    assert(v.host && v.guests==1 && v.peers[0].sent);
    duo_lock_hub(v.session,true);assert(L.duo_locked&&L.info[98]==1);
    duo_lock_hub(v.session,false);assert(!L.duo_locked&&L.info[98]==2);
    duo_remove_guest(v.session,2,5);assert(!removed);
    L.info[16]=9;duo_remove_guest(v.session,2,3);duo_lock_hub(v.session,true);
    assert(!removed&&!L.duo_locked&&pushed==2);
    L.info[16]=8;duo_remove_guest(v.session,2,3);duo_remove_guest(v.session,2,3);
    assert(removed==1);
    consent=false;duo_lobby_status(&v);assert(v.count==0&&!duo_search());
    puts("Duo lobby: consent, response validation, invitation, expiry, host lock and stale guest selection OK");
}
