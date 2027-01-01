#include "core/net/bounded_framer.hpp"
#include "core/net/table_transform.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include <algorithm>
using namespace kritika;using namespace kritika::net;
using B=std::byte;
static u64 hash(std::span<const B> bytes) {
    u64 v=14695981039346656037ull;
    for(auto b:bytes){v^=std::to_integer<u8>(b);v*=1099511628211ull;}return v;
}
static const char* verdict(FrameProbe p) {
    if(p.phase==FramePhase::ready)return "OK";
    if(p.phase==FramePhase::need_header)return "NEED_MORE";
    if(p.phase==FramePhase::need_body)return "INCOMPLETE";
    switch(p.reject){case FrameReject::undersized:return "LEN_TOO_SMALL";case FrameReject::oversized:return "LEN_TOO_LARGE";
    case FrameReject::unknown_profile:return "UNKNOWN_STREAM";default:return "UNEXPECTED";}
}
int main() {
    for(u16 profile:user_stream_profiles) for(std::size_t n:{0u,1u,255u,256u,65529u}) {
        std::vector<B> body(n),frame(n+6);
        for(std::size_t i=0;i<n;++i)body[i]=static_cast<B>((i*13u+9u)&255);
        assert(assemble_clear_frame(profile,0x1234,body,frame));
        std::cout<<"F "<<profile<<" "<<n<<" "<<std::hex<<hash(frame)<<std::dec<<" ";
        for(auto count:{std::size_t{0},std::size_t{5},std::size_t{6},frame.size()-1u,frame.size()})
            std::cout<<verdict(probe_frame(std::span(frame).first(count)))<<" ";
        std::cout<<"\n";
    }
    std::array<B,6> bad{B{5},B{0},B{0xe0},B{0x55},B{0},B{0}};
    std::cout<<"B "<<verdict(probe_frame(bad))<<" ";bad[0]=B{6};bad[2]=B{0};bad[3]=B{0};
    std::cout<<verdict(probe_frame(bad))<<"\n";
    std::array<B,transform_table_size> enc{},dec{};
    for(std::size_t r=0;r<256;++r)for(std::size_t c=0;c<256;++c){
        const auto v=(r+c*7+3)&255;
        enc[r*256+c]=static_cast<B>(v);dec[r*256+v]=static_cast<B>(c);
    }
    for(u32 start:{0u,255u,256u,0xffffffffu,0xfffffffeu,0x12345678u,0x80000000u}) {
        std::vector<B> data(1040);
        for(std::size_t i=0;i<data.size();++i)data[i]=static_cast<B>((i*11u+5u)&255);
        auto original=data;
        TableTransform tr(enc,start),inverse(dec,start);
        assert(tr.apply_at(data,4,256));assert(tr.apply_at(data,260,773));
        std::cout<<"T "<<start<<" "<<static_cast<unsigned>(TableTransform::row(start))<<" "<<tr.counter()<<" "
                 <<std::hex<<hash(data)<<std::dec<<" ";
        assert(inverse.apply_at(data,4,256));assert(inverse.apply_at(data,260,773));
        assert(data==original);std::cout<<std::hex<<hash(data)<<std::dec<<"\n";
    }
}
