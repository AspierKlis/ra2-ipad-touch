// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the SDL host. Hit testing uses window points even while zoomed.
struct PadState {
    Uint64 thumb=0, drag=0, since=0;
    int item=-1;
    bool armed=false, used=false, moved=false, folded=false;
    float x=0,y=0,lastx=0,lasty=0;
} pad;
void pad_reset(){
    if(pad.moved) touch_button(0,false,pad.lastx,pad.lasty);
    pad=PadState{};
}
bool pad_visible(){return touch_ui && controls==Controls::play && usable.h>=600 && usable.w>=800;}
SDL_FRect pad_rect(int i){
    float x=float(usable.x)+14, y=float(usable.y+usable.h)-110;
    if(i>=6) return {x,y-56*(i-5),50,50};
    return {x+68*i,y,62,54};
}
bool pad_event(Uint64 id,Uint32 type,float wx,float wy,float x,float y){
    if(!pad_visible() || !id)return false;
    bool down=type==SDL_EVENT_FINGER_DOWN, up=type==SDL_EVENT_FINGER_UP;
    bool cancel=type==SDL_EVENT_FINGER_CANCELED;
    if(down && !pad.thumb && !pad.drag && !touch::active()){
        for(int i=0;i<11;i++){
            if(pad.folded && i!=5)continue;
            auto r=pad_rect(i);
            if(wx<r.x||wx>=r.x+r.w||wy<r.y||wy>=r.y+r.h)continue;
            pad.thumb=id; pad.item=i; pad.used=false; pad.since=SDL_GetTicks();
            if(i!=0)pad.armed=false;
            return true;
        }
    }
    if(id==pad.thumb){
        if(up||cancel){
            int i=pad.item;
            auto r=pad_rect(i);
            pad.thumb=0; pad.item=-1;
            if(cancel||wx<r.x||wx>=r.x+r.w||wy<r.y||wy>=r.y+r.h)return true;
            if(i==0 && !pad.used)pad.armed=!pad.armed;
            if(i==1){touch_button(1,true,200,180);touch_button(1,false,200,180);}
            if(i==2)press_key(SDLK_S,SDL_SCANCODE_S,"Stop");
            if(i==3)press_key(SDLK_D,SDL_SCANCODE_D,"Deploy");
            if(i==4)press_key(SDLK_T,SDL_SCANCODE_T,"Type");
            if(i==5)pad.folded=!pad.folded;
            if(i>=6){
                bool assign=SDL_GetTicks()-pad.since>=500;
                auto modifier=[](bool on){
                    SDL_Event e{}; e.type=on?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;
                    e.key.key=SDLK_LCTRL;e.key.scancode=SDL_SCANCODE_LCTRL;e.key.down=on;
                    SDL_PushEvent(&e);
                };
                if(assign)modifier(true);
                press_key(SDLK_1+i-6,SDL_Scancode(SDL_SCANCODE_1+i-6),"Team");
                if(assign)modifier(false);
            }
        }
        return true;
    }
    if(down && !pad.drag && (pad.armed||pad.item==0) && !touch::active() && x>8 && x<pic_w-168 && y>32 && y<pic_h-8){
        pad.drag=id;pad.x=x;pad.y=y;pad.used=true;pad.armed=false;
        return true;
    }
    if(id==pad.drag){
        if(!cancel && !pad.moved && hypotf(x-pad.x,y-pad.y)>=6){
            touch_move(pad.x,pad.y);touch_button(0,true,pad.x,pad.y);pad.moved=true;
        }
        if(pad.moved && !cancel){
            pad.lastx=SDL_clamp(x,10.f,float(pic_w-169));
            pad.lasty=SDL_clamp(y,32.f,float(pic_h-10));
            touch_move(pad.lastx,pad.lasty);
        }
        if(up||cancel){
            if(pad.moved)touch_button(0,false,pad.lastx,pad.lasty);
            pad.drag=0;pad.moved=false;
        }
        return true;
    }
    return pad.drag!=0;
}
void pad_draw(float d){
    if(!pad_visible())return;
    const char* labels[]={"BOX","X","STOP","DEP","TYPE",pad.folded?"+":"-","1","2","3","4","5"};
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(renderer,&old);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    for(int i=0;i<11;i++){
        if(pad.folded && i!=5)continue;
        auto r=pad_rect(i); r.x*=d;r.y*=d;r.w*=d;r.h*=d;
        bool on=i==pad.item||(i==0&&(pad.armed||pad.drag));
        SDL_SetRenderDrawColor(renderer,on?14:9,on?113:28,on?107:38,on?230:176);
        SDL_RenderFillRect(renderer,&r);
        SDL_SetRenderDrawColor(renderer,130,231,211,230);SDL_RenderRect(renderer,&r);
        float k=d*1.65f;
        SDL_SetRenderScale(renderer,k,k);
        SDL_SetRenderDrawColor(renderer,234,255,247,255);
        SDL_RenderDebugText(renderer,(r.x+r.w/2)/k-4*SDL_strlen(labels[i]),(r.y+r.h/2)/k-4,labels[i]);
        SDL_SetRenderScale(renderer,1,1);
    }
    SDL_SetRenderDrawBlendMode(renderer,old);
}
