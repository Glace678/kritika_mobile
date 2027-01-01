#include "core/ui/ui.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace kritika::ui {
namespace{
bool finite(Vec2 v) noexcept{return std::isfinite(v.x)&&std::isfinite(v.y);}
bool good(Rect r) noexcept{return std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.w)&&std::isfinite(r.h)&&r.w>0&&r.h>0&&std::isfinite(r.x+r.w)&&std::isfinite(r.y+r.h);}
}
std::size_t TouchTracker::active_count()const noexcept {std::size_t n=0;for(auto c:contacts_)n+=c.active?1U:0U;return n;}
Status TouchTracker::on_touch(const TouchEvent&e)noexcept{
    if(e.time_ns<last_time_||e.action_index>=capacity||!finite(e.position))return{Error::invalid_argument};
    if(e.phase==TouchPhase::cancel){for(auto&c:contacts_)c.active=false;last_time_=e.time_ns;return{};}
    Contact*existing=nullptr,*available=nullptr;
    for(auto&c:contacts_){if(c.active&&c.id==e.pointer_id)existing=&c;else if(!c.active&&!available)available=&c;}
    if(e.phase==TouchPhase::down){
        if(existing)return{Error::invalid_state};
        if(!available)return{Error::insufficient_capacity};
        *available={e.pointer_id,e.position,e.time_ns,true};
    }else if(e.phase==TouchPhase::move||e.phase==TouchPhase::up){
        if(!existing)return{Error::invalid_handle};
        existing->position=e.position;existing->time_ns=e.time_ns;if(e.phase==TouchPhase::up)existing->active=false;
    }else return{Error::invalid_argument};
    last_time_=e.time_ns;return{};
}
void Batch2D::reset(Rect viewport)noexcept {viewport_=good(viewport)?viewport:Rect{};quads_=0;}
Status Batch2D::add_rect(Rect r,u32 rgba)noexcept{
    if(!good(r)||!good(viewport_))return{Error::invalid_argument};
    const float left=std::max(r.x,viewport_.x),top=std::max(r.y,viewport_.y);
    const float right=std::min(r.x+r.w,viewport_.x+viewport_.w),bottom=std::min(r.y+r.h,viewport_.y+viewport_.h);
    if(left>=right||top>=bottom)return{};
    if(quads_==max_quads)return{Error::insufficient_capacity};
    const float u0=(left-r.x)/r.w,v0=(top-r.y)/r.h,u1=(right-r.x)/r.w,v1=(bottom-r.y)/r.h;
    const auto v=quads_*4,ix=quads_*6;const auto base=static_cast<u16>(v);
    vertices_[v]={left,top,u0,v0,rgba};vertices_[v+1]={right,top,u1,v0,rgba};
    vertices_[v+2]={right,bottom,u1,v1,rgba};vertices_[v+3]={left,bottom,u0,v1,rgba};
    constexpr std::array<u16,6> pattern{0,1,2,0,2,3};
    for(std::size_t i=0;i<pattern.size();++i)indices_[ix+i]=static_cast<u16>(base+pattern[i]);
    ++quads_;return{};
}
Result<u32> GlyphLru::touch(u32 glyph)noexcept{
    if(tick_==std::numeric_limits<u64>::max())clear();
    ++tick_;std::size_t victim=0;
    for(std::size_t i=0;i<capacity;++i){
        if(slots_[i].used&&slots_[i].glyph==glyph){slots_[i].stamp=tick_;return{static_cast<u32>(i),Error::ok};}
        if(!slots_[i].used||(slots_[victim].used&&slots_[i].stamp<slots_[victim].stamp))victim=i;
    }
    slots_[victim]={glyph,tick_,true};return{static_cast<u32>(victim),Error::ok};
}
void GlyphLru::clear()noexcept {slots_={};tick_=0;}
Status UiStore::dispatch(UiAction action,float value)noexcept{
    if(model_.revision==std::numeric_limits<u64>::max())return{Error::invalid_state};
    switch(action){
      case UiAction::show_panel:model_.status_flags|=1U;break;
      case UiAction::hide_panel:model_.status_flags&=~1U;break;
      case UiAction::set_value:if(!std::isfinite(value)||value<0||value>1)return{Error::invalid_argument};model_.primary_fraction=value;break;
      default:return{Error::invalid_argument};
    }
    ++model_.revision;return{};
}
} // namespace kritika::ui
