#include "providers/system/settings_scene.h"
#include "core/cover_palette.h"
#include "core/liquid_glass.h"

#include <algorithm>
#include <cmath>

namespace cup::settings {
namespace {
std::string clockText(float seconds)
{
    int n=std::max(0,int(seconds));
    return std::to_string(n/60)+(n%60<10?":0":":")+std::to_string(n%60);
}
Color pick(const std::vector<ThemeColor>& colors,const char* name,Color fallback)
{
    for (const auto& value:colors) if (value.token==name) return value.color;
    return fallback;
}
}

void Scene::expand(bool expanded) { open=expanded; }

void Scene::hero(Rect r)
{
    const auto& t=tokens();
    const auto& s=state;
    const bool floating=s.style==1 || (s.style==2 && open);
    float width=open?480.f:260.f;
    Rect goal{-width/2,floating?float(s.gap):0,width,open?280.f:32.f};
    if (to.width==0 || t.reducedMotion) { from=to=goal; motion.duration=Ms{0}; }
    if (goal!=to) {
        from=morphRect(from,to,motion,now-started);
        to=goal;
        motion=morphMotion(from,to,t);
        started=now;
    }
    Rect bounds=morphRect(from,to,motion,now-started);
    if (now-started<motion.duration) moving=true;
    float k=std::min({1.f,(r.width-14)/480,(r.height-12)/300});
    float cx=r.x+r.width/2;
    float top=r.y+bounds.y*k;
    float a=std::clamp((bounds.height-32)/248,0.f,1.f);
    float ear=std::clamp(1-bounds.y/std::max(float(s.gap),1.f),0.f,1.f)*8*k;
    Rect body{cx+bounds.x*k,top,bounds.width*k,bounds.height*k};
    float radius=std::lerp(16.f,32.f,a)*k;
    auto at=[&](float x,float y,float w,float h) { return Rect{cx+(x-240)*k,top+y*k,w*k,h*k}; };

    Color fill{0,0,0}, title{}, accent{}, glow{0,0,0,0};
    bool light=false;
    for (const auto& theme:t.themes) if (theme.name==s.themeName) {
        fill=theme.island;
        accent=theme.accent;
        light=theme.light;
        title=pick(theme.colors,"titleTextColor",light?Color{25,32,45}:Color{});
        break;
    }
    const bool cover=page==2 && s.cover && (open || s.compact) && tints[track];
    if (cover) {
        std::string key=s.themeName+std::to_string(track)+(open?"card":"pill");
        if (key!=palette) {
            palette=key;
            Tokens themed=t;
            themed.islandColor=fill;
            auto colors=islandCoverColors(*tints[track],themed,Tokens{});
            album=pick(colors,open?"islandCardGlowColor":"islandGlowColor",glow);
            base=pick(colors,"islandColor",fill);
            progress=pick(colors,"liveColor",accent);
        }
        fill=base;
        accent=progress;
        glow=album;
    }
    auto fade=[&](std::string id,Color c) {
        int ms=id=="glow" && open ? (s.fade==0?4000:s.fade==1?2000:800) : 165;
        auto channel=[&](char name,int value) { return static_cast<uint8_t>(std::lround(animate(id+name,float(value),ms))); };
        return Color{channel('r',c.r),channel('g',c.g),channel('b',c.b),channel('a',c.a)};
    };
    fill=fade("base",fill);
    accent=fade("progress",accent);
    title=fade("title",title);
    glow=fade("glow",glow);
    int glass=light?0:s.glass==2 && !open?1:s.glass;
    float tint=s.opacity==0?t.glassDenseOpacity:s.opacity==1?t.glassOpacity:t.glassClearOpacity;
    float opacity=animate("opacityValue",glass?tint:1.f,205);
    marks.push_back({Kind::Clip,r,{},14});
    marks.push_back({Kind::Picture,r,{},0,{},306});
    marks.push_back({Kind::Clip,body,{},radius,{},0,ear});
    marks.push_back({Kind::Lens,body,alpha(fill,opacity),radius,{},glass,ear});
    if (glow.a) {
        float gh=std::min(body.height,48*k);
        marks.push_back({Kind::Glow,{body.x,body.y+body.height-gh,body.width,gh},glow});
    }
    if (glass==1) marks.push_back({Kind::Shine,body,alpha(title,.28f),radius,{},0,ear});
    target(body,"expand");
    const char* song=track?"The Entertainer":"House of the Rising Sun";
    const char* artist=track?"Scott Joplin":"HoliznaCC0";
    float reveal=std::clamp((a-.68f)/.32f,0.f,1.f);
    float pill=std::clamp(1-4*a,0.f,1.f);
    if (pill>0) {
        marks.push_back({Kind::Picture,at(114,4,24,24),alpha({},pill),12*k,{},307+track});
        text(at(146,0,193,32),std::string(song)+" – "+artist,alpha(title,pill),14*k,1);
        for (int i=0;i<4;i++) {
            float ph=playing&&!t.reducedMotion?8+5*std::sin(float(now.count()%900)*.014f+i*2):3;
            box(at(345+i*4,16-ph/2,2.4f,ph),alpha(accent,pill),k);
        }
    }
    if (reveal>0) {
        float tabs=animate("tabsValue",float(s.tabs),210);
        float offset=-54*tabs;
        auto fg=alpha(title,reveal), secondary=alpha(fg,.76f);
        auto control=[&](float x,float y,int glyph,std::string id,float d=35,float font=17,bool on=false) {
            Rect b=at(x-d/2,y-d/2,d,d);
            bool primary=id=="play";
            bool hoverOn=hover==id && !id.empty();
            if (primary || on || hoverOn)
                box(b,primary?fg:alpha(accent,(on?.25f:.14f)*reveal),d*k/2);
            if (glass && !primary && (d>36 || on || hoverOn))
                marks.push_back({Kind::Shine,b,alpha(title,.4f*reveal),d*k/2});
            icon(b,glyph,primary?alpha(fill,reveal):on?fg:secondary,font*k);
            if (!id.empty()) target(b,id);
        };
        float row=27+224*tabs;
        control(40,row,0xe721,"");
        control(88,row,s.light?0xe708:0xe706,"window");
        control(205,row,0xe8d6,"",33,18,true);
        control(240,row,0xe916,"");
        control(275,row,0xe9d5,"");
        control(392,row,0xe890,"");
        control(440,row,0xe713,"");
        marks.push_back({Kind::Picture,at(18,50+offset,108,108),alpha({},reveal),16*k,{},307+track});
        text(at(136,65+offset,334,30),song,fg,20*k,1);
        text(at(136,95+offset,330,23),artist,secondary,16*k);
        text(at(136,118+offset,330,22),track?"Frog Legs · Ragtime Era Favorites":"Free Music Archive",alpha(fg,.6f),13*k);
        text(at(10,172+offset,41,24),clockText(position),secondary,13*k,2);
        text(at(428,172+offset,50,24),"-"+clockText(duration-position),secondary,13*k,2);
        seek=at(52,171+offset,370,26);
        target(seek,"seek");
        float value=std::clamp(position/duration,0.f,1.f);
        box(at(52,182+offset,370,4),alpha(accent,.28f*reveal),2*k);
        float wave=animate("musicWave",s.wave && playing && !t.reducedMotion,380);
        marks.push_back({Kind::Wave,at(52,182+offset,370*value,4),alpha(accent,reveal),k,{},int(now.count()%1000),wave});
        box(at(50+370*value,176+offset,4,16),alpha(accent,reveal),2*k);
        control(36,236+offset,muted?0xe74f:0xe767,"mute",34,16,muted);
        control(81,236+offset,0xe8b1,"shuffle",34,16,shuffle);
        control(172,236+offset,0xe892,"prev",43,21);
        control(240,236+offset,playing?0xe769:0xe768,"play",50,21);
        control(308,236+offset,0xe893,"next",43,21);
        control(399,236+offset,0xe8ee,"repeat",34,16,repeat);
        icon(at(428,219+offset,34,34),0xe8bd,alpha(title,.38f*reveal),15*k);
    }
    marks.push_back({Kind::EndClip});
    marks.push_back({Kind::EndClip});
}
} // namespace cup::settings
