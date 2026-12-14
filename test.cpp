#include <cassert>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
using Uint64=unsigned long long;using Uint32=unsigned;using SDL_Scancode=int;
enum {SDL_EVENT_FINGER_DOWN=1,SDL_EVENT_FINGER_UP,SDL_EVENT_FINGER_CANCELED,SDL_EVENT_KEY_DOWN,SDL_EVENT_KEY_UP,SDLK_S,SDL_SCANCODE_S,SDLK_D,SDL_SCANCODE_D,SDLK_T,SDL_SCANCODE_T,SDLK_LCTRL,SDL_SCANCODE_LCTRL,SDLK_1,SDL_SCANCODE_1};
struct SDL_Event{int type;struct{int key,scancode;bool down;}key;};
struct SDL_FRect{float x,y,w,h;};SDL_FRect usable{0,0,1112,834};
enum class Controls{play,menu}; auto controls=Controls::play;
bool touch_ui=true;int pic_w=960,pic_h=720,buttons=0,downs=0,key=0,mods=0;
namespace touch{bool active(){return false;}}
Uint64 now=0;Uint64 SDL_GetTicks(){return now;}
void touch_button(int b,bool d,float,float){buttons+=d?1:-1;downs+=d;assert(buttons>=0&&buttons<=1);}
void touch_move(float,float){}
void press_key(int k,int,const char*){key=k;}
void SDL_PushEvent(SDL_Event *e){mods++;}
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
 evt(1,1,30,690);now=600;evt(1,2,30,690);assert(mods==2&&key==SDLK_1);
 evt(1,1,370,750);evt(1,2,370,750);assert(pad.folded&&!evt(2,1,30,750));
 pad_reset();controls=Controls::menu;assert(!evt(1,1,30,750));
 puts("PASS: pan, both lift orders, tap guard, reset, team, fold, menu");
}
