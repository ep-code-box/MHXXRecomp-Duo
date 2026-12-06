// Exercises the production classification/touch code; Vulkan replay is checked on device separately.
#include <assert.h>
#include <stdio.h>
#include "../runtime/nvn/vulkan/bottom_hud.c"
volatile uint64_t g_present_count;
static int steps, last_step;
static unsigned art_requests;
void hunterarts_press(unsigned slot){assert(slot<3);art_requests|=1u<<slot;}
void hunterarts_cancel(void){art_requests=0;}
void rt_log(const char *fmt, ...) {(void)fmt;}
void itembar_scroll(int step) {steps++;last_step=step;}
static uint64_t sample(void) {uint64_t b=0;int32_t x=123,y=456;bottom_hud_touch_input(&b,&x,&y);assert(x==123&&y==456);return b;}
// The 160x214 art column -> fitted 320x428 surface.
static void touch(float x,float y) {bottom_hud_touch(true,(uint32_t)(x*2),(uint32_t)((y-24)*2));}
int main(void) {
    bottom_hud_set_size(320,428);g_bottom_hud_on=true;g_present_count=100;
    assert(bottom_hud_group(100,700,580)==-1);
    assert(bottom_hud_group(103,20,20)==-1);
    assert(bottom_hud_group(105,1000,100)==-1); // no map requested
    assert(bottom_hud_group(103,1100,650)==-1); // no native item bar requested
    assert(bottom_hud_group(100,700,580)==0);
    assert(bottom_hud_group(100,700,630)==1);
    assert(bottom_hud_group(100,700,680)==2);
    assert(bottom_hud_visible_arts()==0);
    touch(80,60);assert(sample()==0);
    atomic_store(&last_piece_frame,100);touch(80,60);assert(sample()==0);
    for(int group=0;group<3;group++){BottomDraw d={.group=group};bottom_hud_record(&d);}
    assert(bottom_hud_visible_arts()==7);
    bottom_hud_touch(false,0,0);touch(80,60);assert(sample()==0&&art_requests==1);art_requests=0;
    bottom_hud_touch(false,0,0);assert(sample()==0);
    touch(80,130);assert(sample()==0&&art_requests==2);art_requests=0;
    bottom_hud_touch(false,0,0);touch(80,210);assert(sample()==0&&art_requests==4);art_requests=0;
    bottom_hud_clear_input();assert(sample()==0);
    bottom_hud_touch(false,0,0);touch(80,130);bottom_hud_touch(false,0,0);
    assert(sample()==0&&art_requests==2);art_requests=0;assert(sample()==0);
    touch(80,130);bottom_hud_touch(false,0,0);bottom_hud_clear_input();assert(sample()==0);
    g_present_count=131;assert(bottom_hud_visible_arts()==0);assert(sample()==0);assert(bottom_hud_group(100,700,580)==-1);
    g_present_count=132;atomic_store(&last_piece_frame,132);g_bottom_hud_on=false;touch(80,130);assert(sample()==0);
    puts("PASS: art-only panel; no map/item bar capture; native art requests 1/2/3; no pad combos; empty/stale/hidden/cancel guards");
}
