#include "core/ui/ui.hpp"
#include <iostream>
#include <limits>
#include <cmath>
using namespace kritika;
using namespace kritika::ui;
int checks=0,failures=0;
#define CHECK(x) do{++checks;if(!(x)){++failures;std::cerr<<"fail "<<__LINE__<<" "<<#x<<'\n';}}while(false)
int main(){
    TouchTracker track;
    for(u32 i=0;i<10;++i)CHECK(track.on_touch({i+1,i+100,i,TouchPhase::down,{float(i),float(i)}}));
    CHECK(track.active_count()==10);
    CHECK(!track.on_touch({11,200,0,TouchPhase::down,{1,1}}));
    CHECK(!track.on_touch({11,100,0,TouchPhase::down,{1,1}}));
    CHECK(!track.on_touch({3,100,0,TouchPhase::move,{0,0}}));
    CHECK(!track.on_touch({12,100,0,TouchPhase::move,{std::numeric_limits<float>::quiet_NaN(),0}}));
    CHECK(track.on_touch({12,100,0,TouchPhase::move,{15,20}}));
    CHECK(track.contacts()[0].position.x==15);
    CHECK(track.on_touch({13,100,0,TouchPhase::up,{15,20}}));
    CHECK(track.active_count()==9);
    CHECK(track.on_touch({14,300,0,TouchPhase::down,{42,12}}));
    CHECK(track.active_count()==10);
    CHECK(track.on_touch({15,0,0,TouchPhase::cancel,{0,0}}));CHECK(track.active_count()==0);
    CHECK(!track.on_touch({16,300,11,TouchPhase::down,{0,0}}));
    Batch2D batch;batch.reset({0,0,100,100});
    CHECK(batch.add_rect({-10,-10,20,20},0xff00ffffU));
    CHECK(batch.vertices().size()==4);CHECK(batch.indices().size()==6);
    CHECK(batch.vertices()[0].x==0);CHECK(batch.vertices()[0].u==.5f);
    CHECK(batch.vertices()[2].x==10);CHECK(batch.indices()[5]==3);
    CHECK(batch.add_rect({-20,-20,1,1},0));CHECK(batch.vertices().size()==4);
    CHECK(!batch.add_rect({0,0,-1,10},0));
    for(std::size_t i=1;i<Batch2D::max_quads;++i)CHECK(batch.add_rect({1,1,3,4},0));
    CHECK(batch.vertices().size()==1024);CHECK(!batch.add_rect({1,1,1,1},0));
    for(auto x:batch.indices())CHECK(x<1024);
    GlyphLru glyph;auto keep=glyph.touch(1000);CHECK(keep);
    for(u32 i=1;i<GlyphLru::capacity;++i)CHECK(glyph.touch(i));
    auto hot=glyph.touch(1000);CHECK(hot.value==keep.value);
    for(u32 i=0;i<1000;++i){auto h=glyph.touch(2000+i);CHECK(h);CHECK(h.value<GlyphLru::capacity);}
    UiStore state;CHECK(state.dispatch(UiAction::show_panel));CHECK(state.model().status_flags==1);
    CHECK(!state.dispatch(UiAction::set_value,-1));CHECK(state.model().revision==1);
    CHECK(state.dispatch(UiAction::set_value,.3f));CHECK(state.model().primary_fraction==.3f);
    CHECK(state.dispatch(UiAction::hide_panel));CHECK(state.model().revision==3);CHECK(state.model().status_flags==0);
    std::cout<<"ui_input_batch: "<<checks<<" checks, "<<failures<<" failures\n";return failures?1:0;
}
