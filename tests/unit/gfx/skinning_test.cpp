#ifdef NDEBUG
#undef NDEBUG
#endif
#include "core/gfx/skinning.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
using namespace kritika;
using namespace kritika::gfx;
bool near(float a,float b){return std::abs(a-b)<.001f;}
int main(){
    SkinningPalette p;
    assert(!p.skin_point({},{}) && p.skin_point({},{}).error==Error::invalid_state);
    std::array<Mat4x3,max_bones> m{};
    for(std::size_t i=0;i<m.size();++i)m[i].row[3]=static_cast<float>(i);
    assert(p.assign(m)&&p.size()==512);
    for(u16 i=0;i<512;++i){
        const auto s=p.skin_point({1,2,3},SkinWeights{{i,65535,0,0},{1,0,0,0}});
        assert(s&&near(s.value.x,static_cast<float>(i)+1)&&near(s.value.y,2)&&near(s.value.z,3));
    }
    auto mixed=p.skin_point({1,2,3},SkinWeights{{0,511,0,0},{.25f,.75f,0,0}});
    assert(mixed&&near(mixed.value.x,384.25f));
    auto dir=p.skin_direction({1,0,0},SkinWeights{{511,0,0,0},{1,0,0,0}});
    assert(dir&&near(dir.value.x,1));
    assert(!p.skin_point({},SkinWeights{{512,0,0,0},{1,0,0,0}}));
    assert(!p.skin_point({},SkinWeights{{0,0,0,0},{.5f,0,0,0}}));
    assert(!p.skin_point({},SkinWeights{{0,0,0,0},{-1,2,0,0}}));
    m[511].row[0]=std::numeric_limits<float>::quiet_NaN();
    assert(!p.assign(m)&&p.size()==512&&p.skin_point({},{ }).value.x==0);
    std::array<Mat4x3,513> too_many{};
    assert(p.assign(too_many).error==Error::insufficient_capacity);
}
