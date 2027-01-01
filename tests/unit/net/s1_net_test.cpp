#include "core/net/bounded_framer.hpp"
#include "core/net/table_transform.hpp"
#include "core/net/epoll_tcp_transport.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

using namespace kritika;
using namespace kritika::net;
using B=std::byte;
static void framing() {
    std::array<B,8> p{B{1},B{2},B{3},B{4}};
    std::array<B,64> frame{};
    auto encoded=assemble_clear_frame(user_stream_profiles[0],0x1234,p,frame);
    assert(encoded&&encoded.value==14);
    assert(frame[0]==B{14}&&frame[4]==B{0x34}&&frame[5]==B{0x12});
    assert(probe_frame(std::span(frame).first(5)).phase==FramePhase::need_header);
    assert(probe_frame(std::span(frame).first(6)).phase==FramePhase::need_body);
    assert(probe_frame(std::span(frame).first(14),13).reject==FrameReject::oversized);
    FrameAccumulator accumulator(64);
    for(std::size_t i=0;i<14;++i) {
        auto state=accumulator.append(std::span(frame).subspan(i,1));
        assert(state.consumed==1);
        assert((state.probe.phase==FramePhase::ready)==(i==13));
    }
    assert(std::equal(accumulator.current().begin(),accumulator.current().end(),frame.begin(),frame.begin()+14));
    assert(accumulator.append(frame).consumed==0);
    assert(accumulator.consume());
    std::array<B,28> two{};
    std::copy_n(frame.begin(),14,two.begin());std::copy_n(frame.begin(),14,two.begin()+14);
    auto one=accumulator.append(two);assert(one.consumed==14&&one.probe.phase==FramePhase::ready);
    assert(accumulator.consume());assert(accumulator.append(std::span(two).subspan(14)).probe.phase==FramePhase::ready);
    assert(accumulator.consume());
    frame[0]=B{5};
    auto bad=accumulator.append(frame);assert(bad.consumed==6&&bad.probe.reject==FrameReject::undersized);
    assert(accumulator.append(frame).consumed==0&&!accumulator.consume());
    accumulator.reset_new_session();frame[0]=B{14};frame[2]=B{0};frame[3]=B{0};
    assert(accumulator.append(frame).probe.reject==FrameReject::unknown_profile);
    std::vector<B> maximum(wire_max_frame),payload(wire_max_frame-wire_header_size,B{0xaa});
    assert(assemble_clear_frame(user_stream_profiles[1],0x0000,payload,maximum));
    assert(probe_frame(maximum).prefix.total_length==65535);
    payload.push_back(B{0});assert(!assemble_clear_frame(user_stream_profiles[1],0,payload,maximum));
    std::array<B,6> small{};small.fill(B{0xaa});
    assert(!assemble_clear_frame(user_stream_profiles[0],0,p,small));
    for(auto x:small)assert(x==B{0xaa});
    std::array<B,14> overlap{};overlap[0]=B{42};overlap[1]=B{43};
    assert(assemble_clear_frame(user_stream_profiles[2],1,std::span(overlap).first(2),overlap));
    assert(overlap[6]==B{42}&&overlap[7]==B{43});
}
static void table_transform() {
    std::array<B,transform_table_size> enc{},dec{};
    for(std::size_t r=0;r<256;++r) for(std::size_t c=0;c<256;++c) {
        const auto v=(r+c*7+3)&255;
        enc[r*256+c]=static_cast<B>(v);
        dec[r*256+v]=static_cast<B>(c);
    }
    for(u32 start:{0u,255u,256u,0xfffffffeu,0x12345678u}) {
        std::vector<B> original(1025);
        for(std::size_t i=0;i<original.size();++i)original[i]=static_cast<B>(i&255);
        auto whole=original;auto split=original;
        TableTransform a(enc,start),b(enc,start),inverse(dec,start);
        a.apply(whole);
        for(std::size_t off=0;off<split.size();) {
            auto n=std::min<std::size_t>(17,split.size()-off);
            assert(b.apply_at(split,off,n));off+=n;
        }
        assert(split==whole&&a.counter()==b.counter());
        const auto before=b.counter();assert(!b.apply_at(split,split.size(),1)&&b.counter()==before);
        inverse.apply(whole);assert(whole==original);
        a.reset();assert(a.counter()==start);
    }
}
static void tcp_loopback() {
    // Isolated ephemeral loopback listener. No service account, real server, or external endpoint.
    const int listener=::socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);assert(listener>=0);
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(::bind(listener,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0);
    assert(::listen(listener,1)==0);socklen_t length=sizeof(addr);
    assert(::getsockname(listener,reinterpret_cast<sockaddr*>(&addr),&length)==0);
    EpollTcpTransport client;
    assert(!client.connect_ipv4("invalid",ntohs(addr.sin_port)));
    assert(client.connect_ipv4("127.0.0.1",ntohs(addr.sin_port)));
    for(int i=0;i<50&&client.status().state==ConnectionState::connecting;++i) {
        const auto r=client.poll(20);assert(r.error==Error::ok||r.error==Error::would_block);
    }
    assert(client.status().state==ConnectionState::connected);
    const int server=::accept4(listener,nullptr,nullptr,SOCK_CLOEXEC|SOCK_NONBLOCK);assert(server>=0);
    std::array<B,12> wire{};std::array<B,3> payload{B{8},B{9},B{10}};
    auto framed=assemble_clear_frame(user_stream_profiles[0],123,payload,wire);assert(framed);
    std::array<B,16> rx{};
    assert(client.receive(rx).error==Error::would_block);
    auto sent=client.send(std::span(wire).first(framed.value));assert(sent.bytes==framed.value&&sent.error==Error::ok);
    std::size_t total=0;
    for(int i=0;i<100&&total<framed.value;++i) {
        const auto n=::recv(server,rx.data()+total,rx.size()-total,0);
        if(n>0)total+=static_cast<std::size_t>(n);else ::usleep(1000);
    }
    assert(total==framed.value&&std::equal(rx.begin(),rx.begin()+static_cast<std::ptrdiff_t>(total),wire.begin()));
    assert(::send(server,wire.data(),3,MSG_NOSIGNAL)==3);
    FrameAccumulator parser(64);
    for(int i=0;i<100&&parser.status().phase==FramePhase::need_header;++i) {
        auto r=client.receive(rx);
        if(r.bytes>0){assert(parser.append(std::span(rx).first(r.bytes)).consumed==r.bytes);break;}
        ::usleep(1000);
    }
    assert(parser.status().phase==FramePhase::need_header);
    assert(::send(server,wire.data()+3,framed.value-3,MSG_NOSIGNAL)==static_cast<ssize_t>(framed.value-3));
    assert(::shutdown(server,SHUT_WR)==0);
    for(int i=0;i<100&&parser.status().phase!=FramePhase::ready;++i) {
        auto r=client.receive(rx);
        if(r.bytes>0)assert(parser.append(std::span(rx).first(r.bytes)).consumed==r.bytes);else ::usleep(1000);
    }
    assert(parser.status().phase==FramePhase::ready);
    assert(std::equal(parser.current().begin(),parser.current().end(),wire.begin()));
    for(int i=0;i<100&&client.status().state==ConnectionState::connected;++i) {
        (void)client.receive(rx);::usleep(1000);
    }
    assert(client.status().state==ConnectionState::closing);
    client.close();assert(client.status().state==ConnectionState::disconnected);
    (void)::close(server);(void)::close(listener);
}
int main(){framing();table_transform();tcp_loopback();std::cout<<"S1_NET_PASS\n";}
