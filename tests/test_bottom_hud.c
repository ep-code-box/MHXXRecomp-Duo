// Production panel code: mode changes must suppress hunter HUD without removing the map.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../runtime/nvn/vulkan/bottom_hud.c"
volatile uint64_t g_present_count;
static unsigned art_requests;
void hunterarts_press(unsigned slot){assert(slot<3);art_requests|=1u<<slot;}
void hunterarts_cancel(void){art_requests=0;}
void rt_log(const char *fmt,...){(void)fmt;}
void itembar_scroll(int step){(void)step;}
static void touch(float x,float y){bottom_hud_touch(true,(uint32_t)(x*2),(uint32_t)((y-24)*2));}
static uint64_t sample(void){uint64_t b=0;int32_t x=123,y=456;bottom_hud_touch_input(&b,&x,&y);assert(x==123&&y==456);return b;}
static void record_arts(int group){for(int i=0;i<3;i++){BottomDraw d={.group=group+i};bottom_hud_record(&d);}atomic_store(&last_piece_frame,g_present_count);}
int main(void){
 const unsigned w=640,h=428;uint32_t *picture=calloc(w*h,4);assert(picture);
 bottom_hud_set_size(w,h);g_bottom_hud_on=true;g_present_count=100;
 assert(bottom_hud_group(100,700,580)==-1);bottom_hud_group(103,20,20);
 int map=bottom_hud_group(105,1100,200),arts=bottom_hud_group(100,700,580);
 assert(map>=0&&arts>=0&&map/3!=arts/3);assert(bottom_hud_group(103,1100,650)==-1);
 assert(bottom_hud_visible_arts()==0);touch(220,45);assert(art_requests==0);
 BottomDraw map_draw={.group=map};bottom_hud_record(&map_draw);record_arts(arts);assert(bottom_hud_visible_arts()==7);bottom_hud_touch(false,0,0);
 touch(220,45);assert(art_requests==1&&sample()==0);bottom_hud_touch(false,0,0);art_requests=0;
 touch(220,92);assert(art_requests==2&&sample()==0);bottom_hud_touch(false,0,0);art_requests=0;
 touch(220,145);assert(art_requests==4&&sample()==0);
 assert(bottom_hud_set_prowler(true));assert(art_requests==0&&bottom_hud_visible_arts()==0);
 assert(bottom_hud_group(100,700,580)==-1);assert(bottom_hud_group(105,1100,200)==map);
 assert(!bottom_hud_covers(440,42,w,h));assert(bottom_hud_covers(240,42,w,h));
 record_arts(arts);assert(bottom_hud_visible_arts()==0); // draws captured before the mode switch stay rejected
 bottom_hud_touch(false,0,0);touch(220,92);assert(art_requests==0&&sample()==0);
 bottom_hud_touch(false,0,0);touch(120,45);assert(sample()==(1ull<<BTN_LSTICK));bottom_hud_touch(false,0,0);
 for(unsigned i=0;i<w*h;i++)picture[i]=0x12345678;
 bottom_hud_apply_mode(picture,w,h);assert(picture[42*w+440]!=0x12345678);assert(picture[42*w+240]==0x12345678); // late Hunter GPU copy: strip only arts
 bottom_hud_empty_picture(picture,w,h,true);uint32_t background=picture[0];assert(picture[42*w+440]==background); // town's idle frame has no hunter boxes
 assert(bottom_hud_set_prowler(false));assert(!bottom_hud_set_prowler(false));assert(bottom_hud_visible_arts()==0);
 touch(220,92);assert(art_requests==0);bottom_hud_touch(false,0,0); // don't revive old hunter touches/frames
 record_arts(arts);assert(bottom_hud_visible_arts()==7);touch(220,92);assert(art_requests==2);bottom_hud_clear_input();assert(art_requests==0);
 bottom_hud_empty_picture(picture,w,h,true);assert(picture[42*w+440]!=background);
 assert(bottom_hud_set_prowler(true));assert(bottom_hud_set_prowler(false));assert(bottom_hud_set_prowler(true));assert(bottom_hud_visible_arts()==0); // rapid back-and-forth
 g_present_count=131;assert(sample()==0);g_bottom_hud_on=false;touch(220,145);assert(art_requests==0);
 // Four-row geometry: GPU replay, coverage, late-copy masking and touch all use the Java panel bounds.
 float geometry[9]={80,26,240,186,244,26,318,130,2};bottom_hud_set_duo_geometry(geometry);
 g_bottom_hud_on=true;g_present_count=200;bottom_hud_set_prowler(false);record_arts(arts);bottom_hud_record(&map_draw);
 float bounds[4];box_rect(map/3,0,bounds);assert(bounds[0]==80&&bounds[1]==26&&bounds[2]==240&&bounds[3]==186);
 assert(panel_boxes(arts/3)==3);box_rect(arts/3,0,bounds);assert(bounds[1]==26);float first_bottom=bounds[3];box_rect(arts/3,1,bounds);assert(bounds[1]-first_bottom==2);
 bottom_hud_clear_input();bottom_hud_touch(false,0,0);touch(270,first_bottom+1);assert(art_requests==0);bottom_hud_touch(false,0,0);
 bottom_hud_clear_input();bottom_hud_touch(false,0,0);touch(270,50);assert(art_requests==1);bottom_hud_clear_input();bottom_hud_touch(false,0,0);
 touch(270,80);assert(art_requests==2);bottom_hud_clear_input();bottom_hud_touch(false,0,0);
 touch(270,115);assert(art_requests==4);bottom_hud_clear_input();bottom_hud_touch(false,0,0);
 touch(270,145);assert(art_requests==0);bottom_hud_touch(false,0,0); // favourites below arts must not trigger an art
 touch(160,175);assert(sample()==(1ull<<BTN_LSTICK));bottom_hud_touch(false,0,0); // enlarged map's lower edge
 assert(!bottom_hud_covers(540,242,w,h));
 bottom_hud_set_prowler(true);for(unsigned i=0;i<w*h;i++)picture[i]=0x12345678;
 bottom_hud_apply_mode(picture,w,h);assert(picture[50*w+540]!=0x12345678);assert(picture[242*w+540]==0x12345678);
 bottom_hud_set_prowler(false);record_arts(arts);atomic_store(&panel_frame[arts],0);atomic_store(&panel_frame[arts+1],0);
 bottom_hud_empty_picture(picture,w,h,true);assert(picture[32*w+540]!=picture[0]);assert(picture[182*w+540]!=picture[0]); // all three separate frames remain, including unequipped slots
 bottom_hud_clear_input();bottom_hud_touch(false,0,0);touch(270,50);assert(art_requests==0);bottom_hud_touch(false,0,0);
 touch(270,115);assert(art_requests==1);bottom_hud_clear_input();bottom_hud_touch(false,0,0); // the only equipped art remains usable
 atomic_store(&panel_frame[arts+2],0);bottom_hud_empty_picture(picture,w,h,true);
 assert(picture[32*w+540]!=picture[0]&&picture[182*w+540]!=picture[0]);touch(270,115);assert(art_requests==0);bottom_hud_touch(false,0,0);
 bottom_hud_set_prowler(true);bottom_hud_empty_picture(picture,w,h,true);assert(picture[32*w+540]==picture[0]);
 free(picture);puts("PASS: Hunter/Prowler; four-row geometry replay, touch, coverage and late-copy masking; no hunter actions over favourites");
}
