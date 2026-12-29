#include "audio_feature_consumer.hpp"
#include "local_consent_fixture.hpp"
#include "luma/audio_dsp/filter_candidate.hpp"
#include <cmath>
#include <cstdio>
#include <numbers>
#include <thread>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::render;
using namespace luma::audio_dsp;
using namespace luma::resources;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
constexpr auto ok=Status::ok;
constexpr AudioCaptureToken token{7,8};
constexpr AudioModulationConfig cfg{AudioChannel::peak,256,0,32768,100,200};
constexpr OutputAdmission scene{{{7,1,2},3},4,5,10000};
struct Native {
    AudioCaptureToken stop{};
    unsigned starts{},stops{};
    bool stopped{},released{},readers_detached{};
    Status start_audio(AudioCaptureToken) noexcept {++starts;return ok;}
    Status request_audio_stop(AudioCaptureToken t) noexcept {stop=t;++stops;return ok;}
    Status verify_audio_stopped(AudioCaptureToken t) noexcept {return t==stop&&stopped?ok:Status::busy;}
    Status verify_audio_released(AudioCaptureToken t) noexcept {return t==stop&&released?ok:Status::busy;}
    Status verify_audio_readers_detached(AudioCaptureToken t) noexcept {return t==stop&&readers_detached?ok:Status::busy;}
    Status request_cutoff(std::uint64_t) noexcept {return ok;}
    Status verify_cutoff(std::uint64_t) noexcept {return ok;}
    Status verify_quiescent(std::uint64_t) noexcept {return ok;}
    Status verify_worker_idle(std::uint64_t) noexcept {return ok;}
};
int main() {
    AudioModulator m(cfg);
    AudioWindowFeatures f{{8,0,100},0,0,0,0,{}};
    CHECK(m.configured() && m.update(f,8,100,1000).factor==32768,1);
    auto down=m.update(f,8,200,1000); CHECK(down.active && down.factor==16384,2);
    CHECK(m.update(f,8,300,1000).factor==0,3);
    f.stamp={8,256,301};f.rms=f.peak=32768;
    CHECK(m.update(f,8,350,1000).factor==16384 && m.update(f,8,400,1000).factor==32768,4);
    CHECK(!m.update(f,8,1301,1000).active && m.neutral(1301).factor==32768,5);
    CHECK(!m.update(f,8,1300,1000).active && !m.update(f,8,1302,1000).active,6);
    CHECK(modulate({100,200,255},{16384,true})==(FinalRgb8{50,100,128}) && modulate({1,2,3},{0,false})==(FinalRgb8{1,2,3}),7);
    CHECK(modulate({0,0,0},{32768,true})==(FinalRgb8{0,0,0}),8);
    AudioModulator replay(cfg); f={{8,256,100},0,0,0,0,{}};
    CHECK(replay.update(f,8,100,1000).active,9);
    f.stamp={8,0,101}; CHECK(!replay.update(f,8,101,1000).active,10);
    f.stamp={8,256,102}; CHECK(!replay.update(f,8,102,1000).active,11);
    f.stamp={8,512,103}; f.rms=2;f.peak=1;CHECK(!replay.update(f,8,103,1000).active,12);
    AudioModulator spectral({AudioChannel::bass,1024,1000,32768,100,100});
    f={{8,0,100},0,0,0,0,{}};
    CHECK(!spectral.update(f,8,100,1000).active,13);
    f.spectrum={1000000,0,0,1000000,true};
    CHECK(spectral.update(f,8,100,1000).active && spectral.update(f,8,200,1000).factor==0,14);
    f.stamp={8,256,201};f.spectrum={1000000000,0,0,1000000000,true};
    CHECK(spectral.update(f,8,300,1000).factor==32768,15);
    CHECK(spectral.update(f,8,400,1000).factor==32768,45);
    f.spectrum={UINT64_MAX,0,0,UINT64_MAX,true};CHECK(!spectral.update(f,8,401,1000).active,16);
    AudioModulator invalid({AudioChannel::rms,1025,0,32768,100,100});CHECK(!invalid.configured() && !invalid.update(f,8,301,1000).active,17);
    using Ingress=AudioIngress<2>; using Port=AudioCapturePort<Ingress,Native>;using Issuer=ExclusiveLeaseTable<2>;using Control=MaintenanceInterlock<Issuer,Port,test::Authority>;
    static_assert(!test::RawBooleanStart<Control> && !test::RawPortStart<Port>);
    static_assert(!std::is_constructible_v<Control,Issuer&,Port&,std::uint64_t>);
    Ingress ingress(token);Native native;Port port(ingress,native,{100,10});Issuer issuer(7,{20000,100},3);
    test::Verifier verifier;test::Authority authority(verifier,7,100000,0);Control control(issuer,port,7,authority);test::Bridge bridge{control,0};
    auto required=port.minimum_audio_credits();CHECK(required.ok(),18);
    auto h=issuer.claim(1,*required.get(),0,1);CHECK(h.ok() && control.activate_scope(7)==ok && test::start(authority,bridge,token,*h.get(),1,*required.get(),1,0)==ok,19);
    std::array<std::uint32_t,256> words{};
    CHECK(ingress.publish(token,0,100,words)==ok && port.service(control,token)==ok && ingress.publish(token,256,200,words)==ok && port.service(control,token)==ok,20);
    AudioFeatureConsumer consumer(port,control,token,*h.get(),scene,cfg,500);
    AudioModulation used{};unsigned calls=0;FinalRgb8 pixel{};
    const auto draw=[&](AudioModulation a) noexcept {used=a;pixel=modulate({100,200,255},a);++calls;return ok;};
    CHECK(consumer.render_frame(scene,false,true,200,draw)==Status::conflict && calls==0,21);
    auto wrong=scene;wrong.scene.request.off_fence++;
    CHECK(consumer.render_frame(wrong,true,true,200,draw)==Status::conflict && calls==0,22);
    CHECK(consumer.render_frame(scene,true,true,200,draw)==ok && used.active && used.factor==32768,23);
    CHECK(consumer.render_frame(scene,true,true,400,draw)==ok && used.active && pixel==(FinalRgb8{0,0,0}),24);
    CHECK(consumer.render_frame(scene,true,true,700,draw)==ok && !used.active && pixel==(FinalRgb8{100,200,255}),25);
    words.fill(0x10000000U);
    CHECK(ingress.publish(token,512,701,words)==ok && port.service(control,token)==ok,26);
    auto fake=*h.get();fake.sequence++;
    AudioFeatureConsumer wrong_lease(port,control,token,fake,scene,cfg,500);
    CHECK(wrong_lease.render_frame(scene,true,true,701,draw)==ok && !used.active,27);
    AudioFeatureConsumer wrong_epoch(port,control,AudioCaptureToken{7,9},*h.get(),scene,cfg,500);
    CHECK(wrong_epoch.render_frame(scene,true,true,701,draw)==ok && !used.active,28);
    Ingress other(token);Native n2;Port p2(other,n2,{100,10});CHECK(other.open(token,true)==ok,29);
    CHECK(!control.accepts_audio(token,*h.get(),p2),44);
    AudioFeatureConsumer wrong_port(p2,control,token,*h.get(),scene,cfg,500);
    CHECK(wrong_port.render_frame(scene,true,true,701,draw)==ok && !used.active,30);
    CHECK(consumer.render_frame(scene,true,true,701,[&](AudioModulation a) noexcept {
        if(!a.active || consumer.render_frame(scene,true,true,701,draw)!=Status::busy) return Status::invalid;
        std::thread veto([&]{port.privacy_veto();});veto.join();return ok;
    })==Status::conflict,31);
    CHECK(consumer.render_frame(scene,true,true,702,draw)==ok && !used.active && !ingress.healthy(),32);
    CHECK(port.service(control,token)==Status::conflict && native.stops==1 && issuer.used()==*required.get(),33);
    native.stopped=true;CHECK(control.verify_audio_stopped(7)==Status::busy,34);
    native.released=true;CHECK(control.verify_audio_stopped(7)==Status::busy && issuer.used()==*required.get(),43);
    native.readers_detached=true;CHECK(control.verify_audio_stopped(7)==ok && issuer.used()==ResourceCredits{},35);
    auto renewed=issuer.claim(1,*required.get(),702,703);CHECK(renewed.ok(),49);
    bridge.now=702;CHECK(test::start(authority,bridge,{7,9},*renewed.get(),1,*required.get(),2,702)==Status::conflict && native.starts==1,36);
    CHECK(issuer.used()==*required.get() && issuer.rollback_unbound(*renewed.get(),[]() noexcept {return ok;})==ok,50);
    CHECK(consumer.render_frame(scene,true,true,10000,draw)==Status::conflict,37);
    // Candidate comparison (synthetic samples only). Float64 independent pole
    // recurrence and periodic/symmetric coefficient oracles, no production lock.
    constexpr auto pi=std::numbers::pi;
    const double r=std::exp(-2*pi*15/24000);
    CHECK(std::abs(static_cast<double>(DcBlockerCandidate::pole_q30)/1073741824-r)<=0.5/1073741824,38);
    double max_dc=0,max_periodic=0,max_symmetric=0;
    for(std::size_t i=0;i<512;++i) {
        max_periodic=std::max(max_periodic,std::abs(periodic_hann(i)-32768*(1-std::cos(2*pi*static_cast<double>(i)/512))/2));
        max_symmetric=std::max(max_symmetric,std::abs(hann(i)-32768*(1-std::cos(2*pi*static_cast<double>(i)/511))/2));
    }
    CHECK(max_periodic<=0.751 && max_symmetric<=0.501 && periodic_hann(256)==32768 && periodic_hann(511)>0,39);
    for(unsigned mode=0;mode<5;++mode) {
        DcBlockerCandidate dc;double y=0;std::int32_t prev=0;
        for(unsigned i=0;i<8192;++i) {
            const auto x=static_cast<std::int16_t>(mode==0?12000:mode==1?(i==0?32767:0):mode==2?(i%2?32767:-32768):std::round(12000*std::sin(2*pi*(mode==3?15:1000)*i/24000)));
            y=static_cast<double>(x)-prev+r*y;prev=x;
            const auto got=dc.push(x);max_dc=std::max(max_dc,std::abs(got-y));
            CHECK(max_dc<1.01 && got<=65536 && got>=-65536,40);
            (void)periodic_window_sample(got,i%512);
        }
        dc.reset();CHECK(dc.push(0)==0,41);
    }
    CHECK(periodic_window_sample(65536,256)==32767 && periodic_window_sample(-65536,256)==-32768,42);
    // Compare the two actual candidate paths at a fixed phase after warm-up.
    // Independently verify high-pass frequency response and both window RMS.
    for (const unsigned freq:{15U,1000U}) {
        DcBlockerCandidate dc;double y=0,raw_power=0,filtered_power=0,candidate_power=0,candidate_oracle=0;
        std::int32_t prev=0;AudioBlock a{},b{};a.stamp={8,0,1};b.stamp={8,256,2};
        for (unsigned i=0;i<16000;++i) {
            const auto x=static_cast<std::int16_t>(std::round(12000*std::sin(2*pi*freq*i/24000)));
            y=static_cast<double>(x)-prev+r*y;prev=x;const auto got=dc.push(x);
            if (i>=6400) {raw_power+=static_cast<double>(x)*x;filtered_power+=static_cast<double>(got)*got;}
            if (i>=6400 && i<6912) {
                const auto k=i-6400;if(k<256)a.pcm[k]=x;else b.pcm[k-256]=x;
                const auto z=periodic_window_sample(got,k);candidate_power+=static_cast<double>(z)*z;
                const double oracle=y*(1-std::cos(2*pi*k/512))/4;candidate_oracle+=oracle*oracle;
            }
        }
        const auto omega=2*pi*freq/24000;
        const double expected=std::sqrt((2-2*std::cos(omega))/(1+r*r-2*r*std::cos(omega)));
        const double response=std::sqrt(filtered_power/raw_power);
        CHECK(std::abs(response-expected)<0.001,46);
        StreamWindow stream;CHECK(stream.push(a).status()==Status::busy,47);auto legacy=stream.push(b);
        double mean=0,legacy_power=0;for(auto x:a.pcm)mean+=x;for(auto x:b.pcm)mean+=x;mean/=512;
        for(std::size_t i=0;i<512;++i) {
            const auto x=i<256?a.pcm[i]:b.pcm[i-256];
            const double oracle=(x-mean)*(1-std::cos(2*pi*static_cast<double>(i)/511))/4;legacy_power+=oracle*oracle;
        }
        CHECK(legacy.ok() && std::abs(legacy.get()->rms-std::sqrt(legacy_power/512))<=2 &&
            std::abs(std::sqrt(candidate_power/512)-std::sqrt(candidate_oracle/512))<=2,48);
        std::printf("%u Hz HP gain %.6f, symmetric/mean RMS %u, periodic/HP RMS %.6f\n",freq,response,static_cast<unsigned>(legacy.get()->rms),std::sqrt(candidate_power/512));
    }
    std::printf("50 assertion groups; 40960 DC samples; max DC error %.6f; periodic/symmetric coefficient errors %.6f/%.6f; modulator=%zu consumer=%zu\n",max_dc,max_periodic,max_symmetric,sizeof(AudioModulator),sizeof(consumer));
}
