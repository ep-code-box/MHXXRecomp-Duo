// Run against a throwaway loopback hub. Only the two synthetic identities are used.
#include <assert.h>
#include "hle.h"
#undef HLE_FUNC
#define HLE_FUNC(sym, fn) static void fn(Cpu *c)
#include "net/ldn.c"
static FriendSettings cfg;
void config_path(char *buf,size_t n) { snprintf(buf,n,"/dev/null/test.ini"); }
void config_live_ldn(char *s,size_t n,char *k,size_t m) { if(k) *k=0; if(s) *s=0; }
bool config_live_presence(FriendSettings *p) { *p=cfg;return true; }
void rt_log(const char *msg,...) {}
uint64_t plat_now_ns(void) { return 12345678900ull; }
int main(int argc,char **argv){
    assert(argc==2 && !strncmp(argv[1],"127.0.0.1:",10));
    snprintf(cfg.server,sizeof cfg.server,"%s",argv[1]);
    strcpy(cfg.code,"BBBBBBBBBBBBBBBB");strcpy(cfg.list,"AAAAAAAAAAAAAAAA");
    struct sockaddr_in addr;assert(resolve_host(cfg.server,LOBBY_PORT,&addr));
    uint8_t req[LOBBY_HEADER+NETINFO_SIZE]={0},buf[MAX_FRAME],type;
    lobby_header(req,"");memset(req+24,3,16);
    uint8_t *p=req+LOBBY_HEADER;
    p[NI_SESSION_ID]=13;p[NI_NETWORK_TYPE]=2;p[NI_SSID]=10;p[NI_NODE_MAX]=4;p[NI_NODE_COUNT]=1;
    hsock h=connect_to(&addr,1000);assert(h!=BADSOCK);hset_timeout(h,2000);
    assert(frame_send(h,S_HOST,req,sizeof req,NULL,0));
    assert(frame_recv(h,&type,buf)>=8&&type==S_HOSTED);
    uint64_t id=rd64(buf);
    DuoQuery q={.settings=cfg};DuoLobby out={0};uint64_t ids[15]={0};
    assert(duo_query(&q,&out,ids)==DUO_READY && out.count==1 && !out.peers[0].online);
    memset(p,0,66);p[0]=1;p[1]=1;p[18]=13;
    memcpy(p+2,cfg.list,16);memcpy(p+34,cfg.code,16);memcpy(p+50,cfg.code,16);
    hsock s=connect_to(&addr,1000);assert(s!=BADSOCK);hset_timeout(s,2000);
    assert(frame_send(s,S_PRESENCE,req,LOBBY_HEADER+66,NULL,0));
    assert(frame_recv(s,&type,buf)==11 && type==S_FRIENDS && buf[2]==1);hclose(s);
    assert(duo_query(&q,&out,ids)==DUO_READY && out.peers[0].invited && ids[0]==id);
    LobbyList list={.wanted=id};
    assert(lobby_list(cfg.server,"",1000,&list)==HUB_ONLINE&&list.n==1&&list.ids[0]==id);
    assert(lobby_list(cfg.server,"other",1000,&list)==HUB_ONLINE&&!list.n);
    list.wanted=0;
    assert(lobby_list(cfg.server,"",1000,&list)==HUB_ONLINE&&list.n==1);
    hclose(h);
    puts("C client <-> Go loopback server: mutual presence, invite, scoped search, legacy search OK");
}
