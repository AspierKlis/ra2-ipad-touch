#include <cassert>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
using Uint64=unsigned long long;using Uint32=unsigned;using Uint16=unsigned short;using SDL_Scancode=int;
enum {SDL_EVENT_FINGER_DOWN=1,SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_CANCELED,SDL_EVENT_KEY_DOWN,SDL_EVENT_KEY_UP,SDLK_S,SDL_SCANCODE_S,SDLK_D,SDL_SCANCODE_D,SDLK_T,SDL_SCANCODE_T,SDLK_LCTRL,SDL_SCANCODE_LCTRL,SDLK_1,SDL_SCANCODE_1};
struct SDL_Event{int type;struct{int key,scancode;bool down;}key;};
struct SDL_FRect{float x,y,w,h;};SDL_FRect usable{0,0,1112,834};
enum class Controls{play,menu}; auto controls=Controls::play;
bool touch_ui=true, placing_mode=false, in_special_mode=false, touch_is_active=false;
Uint64 alive_finger=0;
int pic_w=960,pic_h=720,buttons=0,downs=0,right_downs=0,left_downs=0,moves=0,deselects=0,key=0,ctrl_held=0,ctrl_when_key=0,key_count=0;
float last_mx=0,last_my=0;
namespace touch{bool active(){return touch_is_active;}}
Uint64 now=0;Uint64 SDL_GetTicks(){return now;}
bool pad_is_placing(){return placing_mode;}
bool pad_in_mode(){return in_special_mode || placing_mode;}
void pad_deselect_all(){deselects++;}
bool pad_finger_alive(Uint64 id){return alive_finger==0 || alive_finger==id;}
void touch_button(int b,bool d,float,float){
    buttons+=d?1:-1; downs+=d;
    if(d){ if(b==0) left_downs++; else right_downs++; }
    assert(buttons>=0&&buttons<=1);
}
void touch_move(float x,float y){moves++;last_mx=x;last_my=y;}
void hold_modifier(int vk,bool on){if(vk==0x11)ctrl_held=on?1:0;}
void press_key(int k,int,const char*){key=k;ctrl_when_key=ctrl_held;key_count++;}
#define SDL_clamp std::clamp
#include "pad_input.inc"
int main(){
 auto evt=[](int id,int type,float x,float y){return pad_event(id,type,x,y,x,y);};
 assert(!evt(1,1,200,300));
 for(int order=0;order<2;order++){
  assert(evt(1,1,30,750));assert(evt(2,1,150,210));assert(evt(2,9,350,350));assert(buttons==1);
  if(order)evt(1,2,30,750);
  evt(2,2,360,370);if(!order)evt(1,2,30,750);
  assert(!buttons&&!pad.armed&&!pad.drag&&!pad.thumb);
 }
 evt(1,1,30,750);evt(1,2,30,750);assert(pad.armed);
 evt(2,1,150,210);evt(2,2,151,211);assert(downs==2&&!pad.armed);
 evt(1,1,30,750);evt(2,1,200,200);evt(2,9,220,250);pad_reset();assert(!buttons);
 // Toolbar button and armed box-select still work even if touch::active() is temporarily true
 touch_is_active=true;
 assert(evt(1,1,30,750));assert(evt(1,2,30,750));assert(pad.armed);
 assert(evt(2,1,150,210));assert(evt(2,9,160,210));assert(buttons==1);
 assert(evt(2,2,160,210));assert(buttons==0 && !pad.drag);
 touch_is_active=false;
 // Lost finger recovery: if drag finger disappears without UP event, pad_tick cleans it up after 250ms
 alive_finger=99;
 assert(evt(1,1,30,750));assert(evt(1,2,30,750));assert(pad.armed);
 alive_finger=2;
 assert(evt(2,1,150,210));assert(evt(2,9,220,240));assert(buttons==1 && pad.drag==2);
 alive_finger=99;
 now=2000;pad_tick();assert(pad.drag==2 && buttons==1);
 now=2250;pad_tick();assert(pad.drag==0 && buttons==0);
 alive_finger=0;
 // Cancel button deselects units without sending spurious right-click when not in mode
 int rd0=right_downs, ds0=deselects;
 evt(1,1,100,750);evt(1,2,100,750);
 assert(deselects==ds0+1 && right_downs==rd0);
 // Smart building placement
 placing_mode=true;
 int ld0=left_downs, mv0=moves;
 assert(evt(1,1,300,300));assert(evt(1,2,300,300));
 assert(left_downs==ld0 && moves==mv0+1 && last_mx==300 && last_my==300 && pad.place_preview);
 assert(evt(1,1,305,305));assert(evt(1,9,420,380));assert(evt(1,2,420,380));
 assert(left_downs==ld0 && last_mx==420 && last_my==380);
 assert(evt(1,1,430,390));assert(evt(1,2,430,390));
 assert(left_downs==ld0+1 && last_mx==420 && last_my==380);
 rd0=right_downs;
 evt(1,1,100,750);evt(1,2,100,750);
 assert(right_downs==rd0+1 && !pad.place_preview);
 placing_mode=false;
 // Short tap & long press team tests
 now=3000;evt(1,1,30,690);now=3150;evt(1,2,30,690);
 assert(key==SDLK_1&&ctrl_when_key==0&&ctrl_held==0);
 int before=key_count;
 now=4000;evt(1,1,30,690);
 now=4400;pad_tick();assert(key_count==before&&ctrl_held==0);
 now=4500;pad_tick();assert(key_count==before+1&&key==SDLK_1&&ctrl_when_key==1&&ctrl_held==1);
 now=4550;evt(1,2,30,690);assert(key_count==before+1&&ctrl_held==1);
 now=4660;pad_tick();assert(ctrl_held==0);
 evt(1,1,370,750);evt(1,2,370,750);assert(pad.folded&&!evt(2,1,30,750));
 pad_reset();controls=Controls::menu;assert(!evt(1,1,30,750));
 puts("PASS: all touch pad, lost-finger recovery, deselect, and smart building placement tests");
}
