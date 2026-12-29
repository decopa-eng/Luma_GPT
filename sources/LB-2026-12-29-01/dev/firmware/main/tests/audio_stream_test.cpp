#include "audio_ingress.hpp"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <numbers>
#include <thread>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::audio_dsp;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
constexpr AudioCaptureToken token{7,8};
constexpr auto ok=Status::ok;
using Words=std::array<std::uint32_t,audio_hop>;
int main() {
    CHECK(hann(0)==0 && hann(511)==0 && hann(256)==32768 && hann(512)==0,1);
    for(std::size_t i=0;i<512;++i) {
        const double w=(1-std::cos(2*std::numbers::pi*static_cast<double>(i)/511))/2;
        CHECK(hann(i)==hann(511-i) && std::abs(static_cast<double>(hann(i))/32768-w)<=0.5/32768+1e-12,2);
    }
    CHECK(window_sample(-32768,32767,255)==-32767 && window_sample(32767,-32768,256)==32767,3);
    StreamWindow stream; AudioBlock a{},b{};
    a.stamp={8,0,100}; b.stamp={8,256,200}; a.pcm.fill(1234); b.pcm.fill(1234);
    CHECK(stream.push(a).status()==Status::busy,4);
    auto constant=stream.push(b);
    CHECK(constant.ok() && constant.get()->dc==1234 && constant.get()->rms==0 && constant.get()->peak==0 && constant.get()->clipped==0,5);
    a.stamp={8,512,300}; a.pcm.fill(-32768);
    auto overlap=stream.push(a);
    CHECK(overlap.ok() && overlap.get()->stamp==(AudioStamp{8,256,300}) && overlap.get()->clipped==256 && overlap.get()->dc==-15767,6);
    b.stamp={8,1024,400}; CHECK(stream.push(b).status()==Status::invalid && stream.push(b).status()==Status::conflict,7);
    StreamWindow stale; a.stamp={8,0,100}; b.stamp={9,256,200}; CHECK(stale.push(a).status()==Status::busy && stale.push(b).status()==Status::invalid,8);
    StreamWindow time; b.stamp={8,256,100}; CHECK(time.push(a).status()==Status::busy && time.push(b).status()==Status::invalid,9);
    StreamWindow first; a.stamp={8,256,100}; CHECK(first.push(a).status()==Status::invalid,10);
    // Independent Float64 oracle: 128 synthetic contiguous windows; compare
    // every sample against ideal DC and Hann plus aggregate RMS/peak.
    StreamWindow oracle; std::uint32_t seed=1; AudioBlock previous{},current{};
    double max_sample=0,max_rms=0,max_peak=0;
    for(unsigned h=0;h<=128;++h) {
        current.stamp={8,std::uint64_t{h}*256,std::uint64_t{h}+1};
        for(auto& x:current.pcm) {seed=1664525U*seed+1013904223U; x=static_cast<std::int16_t>(static_cast<std::int32_t>(seed>>16)-32768);}
        auto out=oracle.push(current);
        if(h==0) {CHECK(out.status()==Status::busy,11);previous=current;continue;}
        double dc=0,power=0,peak=0; unsigned clips=0;
        for(std::size_t i=0;i<512;++i) dc+=i<256?previous.pcm[i]:current.pcm[i-256];
        dc/=512;
        CHECK(out.ok() && out.get()->dc==static_cast<std::int16_t>(dc) && out.get()->stamp.first_sample==std::uint64_t{h-1}*256,12);
        for(std::size_t i=0;i<512;++i) {
            const auto x=i<256?previous.pcm[i]:current.pcm[i-256];
            const double expected=(static_cast<double>(x)-dc)*(1-std::cos(2*std::numbers::pi*static_cast<double>(i)/511))/4;
            const auto actual=window_sample(x,out.get()->dc,i);
            max_sample=std::max(max_sample,std::abs(expected-actual));
            power+=expected*expected; peak=std::max(peak,std::abs(expected));
            if(x==-32768 || x==32767) ++clips;
        }
        max_rms=std::max(max_rms,std::abs(std::sqrt(power/512)-out.get()->rms));
        max_peak=std::max(max_peak,std::abs(peak-out.get()->peak));
        CHECK(out.get()->clipped==clips && max_sample<=2.0 && max_rms<=2.0 && max_peak<=2.0,13);
        previous=current;
    }
    AudioIngress<2> ingress(token); Words words{}; words.fill(0x10000000U);
    CHECK(ingress.open(token,true)==ok && ingress.publish(token,0,100,words)==ok && ingress.service(token)==ok,14);
    CHECK(ingress.stream_snapshot(token,100,100).status()==Status::conflict,15);
    words.fill(0xf0000000U);
    CHECK(ingress.publish(token,256,200,words)==ok && ingress.service(token)==ok,16);
    auto value=ingress.stream_snapshot(token,200,100);
    CHECK(value.ok() && value.get()->stamp==(AudioStamp{8,0,200}) && value.get()->dc==0 && value.get()->peak==2048,17);
    CHECK(ingress.stream_snapshot(token,199,100).status()==Status::timeout && ingress.stream_snapshot(token,300,100).status()==Status::timeout,18);
    CHECK(ingress.stream_snapshot({7,9},200,100).status()==Status::conflict,19);
    std::atomic<bool> observed{false},vetoed{false}; bool before=false,after=false;
    std::thread consumer([&]{before=ingress.stream_snapshot(token,200,100).ok(); observed.store(true,std::memory_order_release);
        while(!vetoed.load(std::memory_order_acquire)) std::this_thread::yield();
        after=ingress.stream_snapshot(token,200,100).status()==Status::conflict;
    });
    while(!observed.load(std::memory_order_acquire)) std::this_thread::yield();
    ingress.mute(); vetoed.store(true,std::memory_order_release); consumer.join();
    CHECK(before && after,31);
    CHECK(ingress.stream_snapshot(token,200,100).status()==Status::conflict && ingress.open(token,true)==Status::conflict,20);
    CHECK(ingress.purge(token,[]() noexcept {return Status::busy;})==Status::busy,21);
    CHECK(ingress.purge(token,[]() noexcept {return ok;})==ok && ingress.stream_snapshot(token,200,100).status()==Status::conflict,22);
    AudioIngress<2> gap(token); CHECK(gap.open(token,true)==ok && gap.publish(token,0,100,words)==ok && gap.service(token)==ok,23);
    CHECK(gap.publish(token,256,200,words)==ok && gap.service(token)==ok && gap.stream_snapshot(token,200,100).ok(),24);
    CHECK(gap.publish(token,768,300,words)==Status::invalid && gap.stream_snapshot(token,300,200).status()==Status::conflict,25);
    // Fresh object/epoch only after externally verified lifetime cleanup.
    AudioIngress<1> fresh({7,9}); CHECK(fresh.open(token,true)==Status::conflict && fresh.open({7,9},false)==Status::unauthorized && fresh.open({7,9},true)==ok,26);
    CHECK(fresh.publish(token,0,100,words)==Status::conflict && fresh.stream_snapshot({7,9},100,100).status()==Status::conflict,27);
    // Contended mailbox: no partial value can be observed; close is sticky.
    AudioFeatureMailbox mailbox; std::atomic<bool> done{false},failed{false},resume{false}; std::atomic<unsigned> reads{0};
    CHECK(mailbox.publish({{8,1,1},0,1,1,0})==ok,30);
    std::thread reader([&]{
        auto first=mailbox.read();
        if(!first.ok() || first.get()->stamp.first_sample!=1) failed.store(true);
        reads.store(1,std::memory_order_release);
        while(!resume.load(std::memory_order_acquire)) std::this_thread::yield();
        auto second=mailbox.read();
        if(!second.ok() || second.get()->stamp.first_sample!=2) failed.store(true);
        reads.store(2,std::memory_order_release);
        while(!done.load(std::memory_order_acquire)) {
            auto r=mailbox.read(); if(r.ok()) {const auto& v=*r.get(); if(v.stamp.epoch!=8 || v.stamp.first_sample!=v.stamp.end_us || v.peak!=v.rms) failed.store(true); ++reads;}
        }
    });
    while(reads.load(std::memory_order_acquire)<1) std::this_thread::yield();
    const auto handoff=mailbox.publish({{8,2,2},0,2,2,0});
    resume.store(true,std::memory_order_release);
    while(reads.load(std::memory_order_acquire)<2) std::this_thread::yield();
    unsigned writes=handoff==ok?1U:0U;
    for(unsigned i=3;i<=20002;++i) if(mailbox.publish({{8,i,i},0,static_cast<std::uint16_t>(i),static_cast<std::uint16_t>(i),0})==ok) ++writes;
    mailbox.close(); done.store(true,std::memory_order_release); reader.join();
    CHECK(!failed.load() && reads.load()>=2 && handoff==ok && writes>0 && mailbox.read().status()==Status::busy && mailbox.clear()==ok,28);
    CHECK(mailbox.publish({{8,1,1},0,0,0,0})==Status::busy,29);
    std::printf("31 assertion groups; 65536 Float64 sample comparisons; max errors %.6f/%.6f/%.6f; mailbox reads %u writes %u\n",max_sample,max_rms,max_peak,reads.load(),writes);
}
