// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the SDL host. Hit testing uses window points even while zoomed.
struct PadState {
    Uint64 thumb=0, drag=0, since=0, ctrl_until=0, flash_until=0;
    Uint64 place_f1=0;
    Uint64 lost_id=0, lost_since=0;
    int item=-1, flash_item=-1;
    bool armed=false, used=false, moved=false, folded=false, assigned=false;
    bool place_preview=false, place_dragged=false, place_confirm=false;
    float x=0,y=0,lastx=0,lasty=0;
    float place_px=0,place_py=0,place_dx=0,place_dy=0;
} pad;
void pad_release_ctrl(){
    if(pad.ctrl_until){
        pad.ctrl_until=0;
        hold_modifier(0x11,false);
    }
}
void pad_clear_place(){
    pad.place_f1=0;
    pad.place_preview=false; pad.place_dragged=false;
    pad.place_confirm=false;
}
void pad_reset(){
    pad_release_ctrl();
    if(pad.moved) touch_button(0,false,pad.lastx,pad.lasty);
    pad=PadState{};
}
bool pad_visible(){return touch_ui && controls==Controls::play && usable.h>=600 && usable.w>=800;}
SDL_FRect pad_rect(int i){
    float x=float(usable.x)+14, y=float(usable.y+usable.h)-110;
    if(i>=6) return {x,y-56*(i-5),50,50};
    return {x+68*i,y,62,54};
}
void pad_assign_team(int i, Uint64 now){
    pad.assigned=true;
    pad.flash_item=i;
    pad.flash_until=now+700;
    if(!pad.ctrl_until) hold_modifier(0x11,true);
    pad.ctrl_until=now+160;
    press_key(SDLK_1+i-6,SDL_Scancode(SDL_SCANCODE_1+i-6),"TeamAssign");
}
void pad_check_lost_fingers(Uint64 now){
    Uint64 active_id = pad.drag ? pad.drag : (pad.thumb ? pad.thumb : pad.place_f1);
    if(!active_id){
        pad.lost_id=0; pad.lost_since=0;
        return;
    }
    if(pad_finger_alive(active_id)){
        pad.lost_id=0; pad.lost_since=0;
        return;
    }
    if(pad.lost_id!=active_id){
        pad.lost_id=active_id; pad.lost_since=now;
        return;
    }
    if(now-pad.lost_since<250) return;
    if(active_id==pad.drag){
        if(pad.moved) touch_button(0,false,pad.lastx,pad.lasty);
        pad.drag=0; pad.moved=false;
    } else if(active_id==pad.thumb){
        pad.thumb=0; pad.item=-1; pad.assigned=false;
    } else if(active_id==pad.place_f1){
        pad_clear_place();
    }
    pad.lost_id=0; pad.lost_since=0;
}
void pad_tick(){
    Uint64 now=SDL_GetTicks();
    pad_check_lost_fingers(now);
    if(pad.ctrl_until && now>=pad.ctrl_until) pad_release_ctrl();
    if(pad.thumb && pad.item>=6 && !pad.assigned && now-pad.since>=500){
        pad_assign_team(pad.item, now);
    }
    if((pad.place_preview || pad.place_f1) && !pad_is_placing()){
        pad_clear_place();
    }
}
bool pad_event(Uint64 id,Uint32 type,float wx,float wy,float x,float y){
    if(!pad_visible() || !id)return false;
    bool down=type==SDL_EVENT_FINGER_DOWN, up=type==SDL_EVENT_FINGER_UP;
    bool cancel=type==SDL_EVENT_FINGER_CANCELED;
    if(down && !pad.thumb && !pad.drag && !pad.place_f1){
        for(int i=0;i<11;i++){
            if(pad.folded && i!=5)continue;
            auto r=pad_rect(i);
            if(wx<r.x||wx>=r.x+r.w||wy<r.y||wy>=r.y+r.h)continue;
            pad.thumb=id; pad.item=i; pad.used=false; pad.assigned=false; pad.since=SDL_GetTicks();
            if(i!=0)pad.armed=false;
            return true;
        }
    }
    if(id==pad.thumb){
        if(!up && !cancel && pad.item>=6 && !pad.assigned){
            auto r=pad_rect(pad.item);
            if(wx<r.x-12||wx>=r.x+r.w+12||wy<r.y-12||wy>=r.y+r.h+12){
                pad.thumb=0; pad.item=-1;
                return true;
            }
            Uint64 now=SDL_GetTicks();
            if(now-pad.since>=500) pad_assign_team(pad.item, now);
        }
        if(up||cancel){
            int i=pad.item;
            bool was_assigned=pad.assigned;
            auto r=pad_rect(i);
            pad.thumb=0; pad.item=-1; pad.assigned=false;
            if(cancel||wx<r.x||wx>=r.x+r.w||wy<r.y||wy>=r.y+r.h)return true;
            if(i==0 && !pad.used)pad.armed=!pad.armed;
            if(i==1){
                pad.armed=false;
                pad_clear_place();
                pad_deselect_all();
                if(pad_in_mode()){
                    float cx=float(pic_w-168)*0.5f, cy=float(pic_h)*0.5f;
                    touch_move(cx,cy);
                    touch_button(1,true,cx,cy);
                    touch_button(1,false,cx,cy);
                }
                pad.flash_item=1;
                pad.flash_until=SDL_GetTicks()+220;
            }
            if(i==2)press_key(SDLK_S,SDL_SCANCODE_S,"Stop");
            if(i==3)press_key(SDLK_D,SDL_SCANCODE_D,"Deploy");
            if(i==4)press_key(SDLK_T,SDL_SCANCODE_T,"Type");
            if(i==5)pad.folded=!pad.folded;
            if(i>=6 && !was_assigned){
                Uint64 now=SDL_GetTicks();
                if(now-pad.since>=500) pad_assign_team(i, now);
                else {
                    pad_release_ctrl();
                    press_key(SDLK_1+i-6,SDL_Scancode(SDL_SCANCODE_1+i-6),"TeamSelect");
                }
            }
        }
        return true;
    }
    // Smart building placement detection: when a building is picked up, 1st tap or drag moves preview only; 2nd tap near preview places it.
    if(!pad.drag && !touch::active() && pad_is_placing()){
        if(down && !pad.place_f1 && x>=0 && x<pic_w-168 && y>=16 && y<pic_h){
            pad.place_f1=id;
            pad.place_dx=x; pad.place_dy=y;
            pad.place_dragged=false;
            pad.place_confirm=pad.place_preview && hypotf(x-pad.place_px,y-pad.place_py)<=44.f;
            if(!pad.place_confirm){
                pad.place_px=x; pad.place_py=y; pad.place_preview=true;
                touch_move(x,y);
            }
            return true;
        }
        if(id==pad.place_f1){
            float cx=SDL_clamp(x,10.f,float(pic_w-169));
            float cy=SDL_clamp(y,32.f,float(pic_h-10));
            if(!up && !cancel){
                if(!pad.place_dragged && hypotf(cx-pad.place_dx,cy-pad.place_dy)>=8.f){
                    pad.place_dragged=true;
                    pad.place_confirm=false;
                }
                if(pad.place_dragged || !pad.place_confirm){
                    pad.place_px=cx; pad.place_py=cy; pad.place_preview=true;
                    touch_move(cx,cy);
                }
            }
            if(up||cancel){
                pad.place_f1=0;
                if(!cancel && !pad.place_dragged && pad.place_confirm){
                    touch_move(pad.place_px,pad.place_py);
                    touch_button(0,true,pad.place_px,pad.place_py);
                    touch_button(0,false,pad.place_px,pad.place_py);
                }
                pad.place_dragged=false;
                pad.place_confirm=false;
            }
            return true;
        }
    } else if(id==pad.place_f1){
        if(up||cancel) pad_clear_place();
        return true;
    }
    if(down && !pad.drag && (pad.armed||pad.item==0) && (pad.armed||!touch::active()) && x>=0 && x<pic_w-168 && y>=16 && y<pic_h){
        pad.drag=id;pad.x=SDL_clamp(x,10.f,float(pic_w-169));pad.y=SDL_clamp(y,32.f,float(pic_h-10));
        pad.lastx=pad.x;pad.lasty=pad.y;
        pad.used=true;pad.armed=false;pad.moved=false;
        touch_move(pad.x,pad.y);
        return true;
    }
    if(id==pad.drag){
        if(!cancel && !pad.moved && hypotf(x-pad.x,y-pad.y)>=3.5f){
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
    pad_tick();
    if(!pad_visible())return;
    static const Uint16 kZhGlyphs[][16] = {
        {0x0000,0x1000,0x13fc,0x1200,0x7efc,0x3220,0x3220,0x3af8,0x7e20,0x5220,0x52fc,0x1200,0x1300,0x13fc,0x0000,0x0000}, // 0: 框
        {0x0000,0x0240,0x2240,0x37f8,0x1440,0x0040,0x77fc,0x11a0,0x11a0,0x1120,0x132c,0x1638,0x3c00,0x47fc,0x0000,0x0000}, // 1: 选
        {0x0000,0x4000,0x7ffc,0x224c,0x2248,0x3e48,0x2248,0x2258,0x3e70,0x2230,0x2330,0x3e78,0x62cc,0x0284,0x0200,0x0000}, // 2: 取
        {0x0000,0x2044,0x364c,0x1348,0x0040,0x43fc,0x720c,0x020c,0x03fc,0x120c,0x33fc,0x220c,0x620c,0x621c,0x0000,0x0000}, // 3: 消
        {0x0000,0x1040,0x17fc,0x3000,0x33f8,0x7218,0x73f8,0x17fc,0x1c04,0x13f8,0x1370,0x1040,0x3040,0x30c0,0x0000,0x0000}, // 4: 停
        {0x0000,0x0180,0x0180,0x0180,0x1180,0x11f8,0x11f8,0x1180,0x1180,0x1180,0x1180,0x1180,0x7ffc,0x7ffc,0x0000,0x0000}, // 5: 止
        {0x0000,0x0800,0x0c7c,0x7f4c,0x3248,0x1248,0x7f58,0x7f48,0x004c,0x3f44,0x2344,0x235c,0x3f58,0x2340,0x0000,0x0000}, // 6: 部
        {0x0000,0x3ff8,0x36d8,0x3ff8,0x0300,0x1fd8,0x1ff0,0x7ffc,0x678c,0x0ff0,0x3810,0x7ff0,0x1810,0x1ff0,0x0000,0x0000}, // 7: 署
        {0x0000,0x3ff8,0x7ffc,0x600c,0x6fec,0x600c,0x600c,0x67cc,0x644c,0x644c,0x67cc,0x600c,0x600c,0x6018,0x0000,0x0000}, // 8: 同
        {0x0000,0x1110,0x0930,0x0d20,0x7ffc,0x0760,0x0d30,0x3918,0x2100,0x7ffc,0x0380,0x02c0,0x0c70,0x781c,0x2000,0x0000}, // 9: 类
        {0x0000,0x08c0,0x0880,0x49fc,0x49fc,0x4910,0x4b90,0x4a90,0x48d0,0x7860,0x4860,0x08e0,0x0998,0x0f0c,0x0000,0x0000}, // 10: 收
        {0x0000,0x0800,0x08f8,0x3e08,0x0808,0x0808,0x7ff8,0x0880,0x2880,0x2e84,0x28cc,0x78f8,0x4c00,0x47fc,0x0000,0x0000}, // 11: 起
        {0x0000,0x3ff8,0x2018,0x3018,0x3ff8,0x2240,0x2ff8,0x2240,0x3ffc,0x2590,0x2490,0x2470,0x6770,0x461c,0x0000,0x0000}, // 12: 展
        {0x0000,0x3ff8,0x3ff8,0x0460,0x0460,0x0460,0x0660,0x7ffc,0x0460,0x0460,0x0c60,0x0860,0x1860,0x3060,0x0000,0x0000}, // 13: 开
    };
    auto draw_zh=[&](int g, float ox, float oy, float s){
        for(int row=0;row<16;row++){
            Uint16 bits=kZhGlyphs[g][row];
            if(!bits) continue;
            for(int col=0;col<16;col++){
                if(bits & (1u<<(15-col))){
                    SDL_FRect px={ox+col*s, oy+row*s, s+0.3f, s+0.3f};
                    SDL_RenderFillRect(renderer,&px);
                }
            }
        }
    };
    Uint64 now=SDL_GetTicks();
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(renderer,&old);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    for(int i=0;i<11;i++){
        if(pad.folded && i!=5)continue;
        auto r=pad_rect(i); r.x*=d;r.y*=d;r.w*=d;r.h*=d;
        bool flash=(i==pad.flash_item && now<pad.flash_until);
        bool on=i==pad.item||(i==0&&(pad.armed||pad.drag));
        if(flash) SDL_SetRenderDrawColor(renderer,32,168,92,235);
        else SDL_SetRenderDrawColor(renderer,on?14:9,on?113:28,on?107:38,on?230:176);
        SDL_RenderFillRect(renderer,&r);
        if(i>=6 && pad.thumb && i==pad.item && !pad.assigned){
            float prog=float(now-pad.since)/500.f;
            if(prog>1.f) prog=1.f;
            if(prog>0.f){
                SDL_FRect bar={r.x+2*d, r.y+r.h-6*d, (r.w-4*d)*prog, 4*d};
                SDL_SetRenderDrawColor(renderer,255,215,64,240);
                SDL_RenderFillRect(renderer,&bar);
            }
        }
        if(flash) SDL_SetRenderDrawColor(renderer,255,224,96,255);
        else SDL_SetRenderDrawColor(renderer,130,231,211,230);
        SDL_RenderRect(renderer,&r);
        SDL_SetRenderDrawColor(renderer,234,255,247,255);
        if(i<6){
            int g0=(i==5?(pad.folded?12:10):i*2), g1=g0+1;
            float s=d*1.35f, gap=3.f*d, tw=32.f*s+gap, th=16.f*s;
            float ox=r.x+(r.w-tw)*0.5f, oy=r.y+(r.h-th)*0.5f;
            draw_zh(g0, ox, oy, s);
            draw_zh(g1, ox+16.f*s+gap, oy, s);
        } else {
            char digit[2]={char('1'+i-6),0};
            float k=d*1.85f;
            SDL_SetRenderScale(renderer,k,k);
            SDL_RenderDebugText(renderer,(r.x+r.w/2)/k-4,(r.y+r.h/2)/k-4,digit);
            SDL_SetRenderScale(renderer,1,1);
        }
    }
    SDL_SetRenderDrawBlendMode(renderer,old);
}
