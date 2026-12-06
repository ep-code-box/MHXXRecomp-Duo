// Direct art requests, adapted from MHGURecomp 0.21.4 input_view.c (Rokk, MIT).
// JP call sites verified against main 1.5.1; the game still checks gauge/availability.
#include "../hle.h"
#include "../game/addr.h"
#include "hunterarts.h"
#include <pthread.h>
#include <stdatomic.h>
#define FN_NO_INPUT 0x47bc78u
#define NO_INPUT_LR 0x4a4ae0u
#define FN_REQ_CLEAR 0x482ea0u
#define WIPE_LR 0x47bdb4u
#define FN_QUEST_STATE 0x5a2780u
#define G_QUEST 0x1a5a98cu
#define PL_ART_REQ 0x143cu
#define TTL_NS 200000000ull
static pthread_mutex_t art_lock=PTHREAD_MUTEX_INITIALIZER;
static unsigned pending;
static uint64_t pressed_ns;
static atomic_bool input_allowed;
static _Thread_local uint32_t wiped;
void hunterarts_cancel(void){pthread_mutex_lock(&art_lock);pending=0;pthread_mutex_unlock(&art_lock);}
void hunterarts_input_allowed(bool allowed){atomic_store(&input_allowed,allowed);if(!allowed)hunterarts_cancel();}
void hunterarts_press(unsigned slot){
    if(slot>=3||!atomic_load(&input_allowed))return;
    pthread_mutex_lock(&art_lock);pending|=1u<<slot;pressed_ns=plat_now_ns();pthread_mutex_unlock(&art_lock);
}
static void req_clear(Cpu *c){if(c->r[14]==WIPE_LR)wiped=c->r[0];fnhook_call_original(c,FN_REQ_CLEAR);}
static bool ending(Cpu *c){
    uint32_t q=LD32(G_QUEST);if(!q||!kernel_mapped(q,4))return true;
    uint32_t quest=LD32(q);if(!quest||!kernel_mapped(quest,0x51))return true;
    uint32_t saved[16];for(int i=0;i<16;i++)saved[i]=c->r[i];
    c->r[0]=quest;c->r[1]=5;c->r[2]=0;guest_call(c,FN_QUEST_STATE);bool result=c->r[0]==1;
    for(int i=0;i<16;i++)c->r[i]=saved[i];return result;
}
static void no_input(Cpu *c){
    uint32_t pl=c->r[0];bool ours=c->r[14]==NO_INPUT_LR&&kernel_mapped(pl,PL_ART_REQ+4)&&(LD8(pl+0x13cc)&1);
    wiped=0;fnhook_call_original(c,FN_NO_INPUT);if(!ours)return;
    pthread_mutex_lock(&art_lock);unsigned fresh=pending;uint64_t when=pressed_ns;pending=0;pthread_mutex_unlock(&art_lock);
    if(!fresh||!atomic_load(&input_allowed)||plat_now_ns()-when>=TTL_NS||wiped==pl||ending(c))return;
    ST32(pl+PL_ART_REQ,LD32(pl+PL_ART_REQ)|(fresh&7u));
}
void hunterarts_init(void){
    fnhook_set(FN_NO_INPUT,hle_register("hunterarts:no_input",no_input));
    fnhook_set(FN_REQ_CLEAR,hle_register("hunterarts:req_clear",req_clear));
}
