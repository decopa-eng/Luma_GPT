#include "audio_ingress.hpp"
#include "local_consent_fixture.hpp"
#include "luma/audio_dsp/reference_fft.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::audio_dsp;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
using Samples=std::array<std::int16_t,512>;
constexpr auto ok=Status::ok;
constexpr double pi=std::numbers::pi;
struct Oracle { double re{},im{}; };
Oracle dft(const Samples& samples,std::size_t k) {
    Oracle v;
    for(std::size_t n=0;n<samples.size();++n) {
        const auto angle=2*pi*static_cast<double>(k*n)/512;
        v.re+=samples[n]*std::cos(angle)/512;
        v.im-=samples[n]*std::sin(angle)/512;
    }
    return v;
}
struct Native {
    AudioCaptureToken stop{};
    bool stopped{},released{};
    Status start_audio(AudioCaptureToken) noexcept {return Status::ok;}
    Status request_audio_stop(AudioCaptureToken t) noexcept {stop=t;return Status::ok;}
    Status verify_audio_stopped(AudioCaptureToken t) noexcept {return t==stop&&stopped?Status::ok:Status::busy;}
    Status verify_audio_released(AudioCaptureToken t) noexcept {return t==stop&&released?Status::ok:Status::busy;}
    Status verify_audio_readers_detached(AudioCaptureToken t) noexcept {return t==stop?Status::ok:Status::conflict;}
    Status request_cutoff(std::uint64_t) noexcept {return Status::ok;}
    Status verify_cutoff(std::uint64_t) noexcept {return Status::ok;}
    Status verify_quiescent(std::uint64_t) noexcept {return Status::ok;}
    Status verify_worker_idle(std::uint64_t) noexcept {return Status::ok;}
};
struct BadBackend { Status transform(FftWorkspace&) noexcept {return Status::driver_fault;} };
int main() {
    CHECK(cosine(0)==32768 && cosine(128)==0 && cosine(256)==-32768 && cosine(384)==0,1);
    for(std::size_t k=0;k<512;++k) CHECK(std::abs(cosine(k)-32768*std::cos(2*pi*static_cast<double>(k)/512))<=0.500001,2);
    CHECK(rounded_half_stage(32768)==1 && rounded_half_stage(-32768)==-1 && rounded_half_stage(-32767)==0,3);
    CHECK(bin_power({3,4},0)==25 && bin_power({3,4},1)==50 && bin_power({3,4},256)==25,4);
    CHECK(band_overlap(0,0,60)==0 && band_overlap(256,10000,12000)==0 && band_overlap(5,60,250)+band_overlap(5,250,2000)==48000,5);
    ReferenceFft512 fft; FftWorkspace w{}; Samples raw{};
    w[0].im=1; CHECK(fft.transform(w)==Status::invalid,6);
    for(auto& x:w) x={-32768,0};
    CHECK(fft.transform(w)==ok && w[0].re==-32768 && w[256].re==0,7);
    for(std::size_t i=0;i<512;++i) w[i]={static_cast<std::int16_t>(i%2? -16384:16384),0};
    CHECK(fft.transform(w)==ok && w[256].re==16384 && w[0].re==0,8);
    for(std::size_t i=0;i<512;++i) w[i]={static_cast<std::int16_t>(i%2?-32768:32767),0};
    CHECK(fft.transform(w)==Status::resource_limit && w[256].re==32767,31);
    double max_bin=0,max_energy_error=0; unsigned compares=0;
    std::uint32_t seed=31;
    for(unsigned mode=0;mode<12;++mode) {
        for(std::size_t n=0;n<512;++n) {
            const auto angle=2*pi*static_cast<double>(n)/512;
            double x=0;
            switch(mode) {
                case 0: x=0;break;
                case 1: x=16384;break;
                case 2: x=n==17?32767:0;break;
                case 3: x=16000*std::sin(3*angle);break;
                case 4: x=16000*std::cos(21*angle);break;
                case 5: x=16000*std::sin(128*angle);break;
                case 6: x=16000*std::cos(256*angle);break;
                case 7: x=9000*std::sin(3*angle)+7000*std::cos(20*angle)+5000*std::sin(100*angle);break;
                case 8: x=12000*std::sin(5.4*angle);break;
                default: seed=1664525U*seed+1013904223U;x=static_cast<double>(static_cast<std::int32_t>(seed>>16)-32768);break;
            }
            raw[n]=static_cast<std::int16_t>(std::round(x)); w[n]={raw[n],0};
        }
        CHECK(fft.transform(w)==ok,9);
        for(std::size_t k=0;k<512;++k) {
            const auto v=dft(raw,k);
            max_bin=std::max({max_bin,std::abs(v.re-w[k].re),std::abs(v.im-w[k].im)});
            CHECK(max_bin<=5.0,10); ++compares;
        }
        AudioBlock a{},b{}; a.stamp={8,0,100};b.stamp={8,256,200};
        std::int32_t sum=0;
        for(std::size_t n=0;n<512;++n) {sum+=raw[n];if(n<256)a.pcm[n]=raw[n];else b.pcm[n-256]=raw[n];}
        SpectralWindow<ReferenceFft512> stream;
        CHECK(stream.push(a).status()==Status::busy,11);
        auto result=stream.push(b);
        CHECK(result.ok() && result.get()->spectrum.valid && result.get()->stamp==(AudioStamp{8,0,200}),12);
        const auto actual=result.get()->spectrum;
        const auto dc=static_cast<std::int16_t>(sum/512);
        double mean_sq=0;
        for(std::size_t n=0;n<512;++n) {
            const auto h=static_cast<double>(hann(n))/32768; mean_sq+=h*h/512;
            raw[n]=window_sample(raw[n],dc,n);
        }
        double totals[4]{};
        constexpr double edges[]{60,250,2000,10000};
        for(std::size_t k=0;k<=256;++k) {
            const auto v=dft(raw,k); const double power=(v.re*v.re+v.im*v.im)*(k==0||k==256?1:2)*4/mean_sq;
            totals[3]+=power;
            if(k==0||k==256) continue;
            const double f=static_cast<double>(k)*24000/512;
            for(unsigned j=0;j<3;++j) totals[j]+=power*std::max(0.0,std::min(f+24000.0/1024,edges[j+1])-std::max(f-24000.0/1024,edges[j]))/(24000.0/512);
        }
        const std::uint64_t values[]{actual.bass,actual.mid,actual.treble,actual.total};
        for(unsigned j=0;j<4;++j) {
            const auto err=std::abs(static_cast<double>(values[j])-totals[j]);max_energy_error=std::max(max_energy_error,err);
            CHECK(err<=std::max(200000.0,totals[j]*0.02),13);
        }
        if(mode<=1) CHECK(actual.total==0,14);
        if(mode==3) CHECK(actual.bass>actual.mid*10 && actual.bass>actual.treble*10,15);
        if(mode==4) CHECK(actual.mid>actual.bass*10 && actual.mid>actual.treble*10,16);
        if(mode==5) CHECK(actual.treble>actual.bass*10 && actual.treble>actual.mid*10,17);
        b.stamp.first_sample=768;CHECK(stream.push(b).status()==Status::invalid && stream.push(b).status()==Status::conflict,18);
    }
    FftWorkspace malformed{}; malformed[0].im=1;CHECK(spectrum(malformed).status()==Status::invalid,19);
    for(auto& x:malformed)x={32767,0};
    CHECK(spectrum(malformed).status()==Status::resource_limit,20);
    SpectralWindow<BadBackend> bad; AudioBlock a{},b{};a.stamp={8,0,100};b.stamp={8,256,200};
    CHECK(bad.push(a).status()==Status::busy && bad.push(b).status()==Status::driver_fault && bad.push(b).status()==Status::conflict,21);
    constexpr AudioCaptureToken token{7,8};
    AudioIngress<2,SpectralWindow<ReferenceFft512>> ingress(token);
    std::array<std::uint32_t,256> words{};words.fill(0x10000000U);
    CHECK(ingress.open(token,false)==Status::unauthorized && ingress.open(token,true)==ok,22);
    CHECK(ingress.publish(token,0,100,words)==ok && ingress.service(token)==ok && ingress.stream_snapshot(token,100,100).status()==Status::conflict,23);
    words.fill(0xf0000000U);CHECK(ingress.publish(token,256,200,words)==ok && ingress.service(token)==ok,24);
    auto value=ingress.stream_snapshot(token,200,100);CHECK(value.ok() && value.get()->spectrum.valid && value.get()->spectrum.total>0,25);
    CHECK(ingress.stream_snapshot({7,9},200,100).status()==Status::conflict && ingress.stream_snapshot(token,300,100).status()==Status::timeout,26);
    ingress.mute();CHECK(ingress.stream_snapshot(token,200,100).status()==Status::conflict && ingress.purge(token,[]() noexcept {return Status::busy;})==Status::busy,27);
    CHECK(ingress.purge(token,[]() noexcept {return ok;})==ok && ingress.open(token,true)==Status::conflict,28);
    AudioIngress<1> levels(token);CHECK(levels.open(token,true)==ok && levels.publish(token,0,100,words)==ok && levels.service(token)==ok && levels.publish(token,256,200,words)==ok && levels.service(token)==ok,29);
    auto v=levels.stream_snapshot(token,200,100);CHECK(v.ok() && !v.get()->spectrum.valid,30);
    using Ingress=AudioIngress<2,SpectralWindow<ReferenceFft512>>;
    using Issuer=luma::resources::ExclusiveLeaseTable<1>;
    using Port=AudioCapturePort<Ingress,Native>;
    Issuer issuer(7,{20000,100},1); Native native; Ingress owned(token); Port port(owned,native,{100,20});
    using Control=MaintenanceInterlock<Issuer,Port,test::Authority>;
    test::Verifier verifier; test::Authority authority(verifier,7,100000,0);
    Control interlock(issuer,port,7,authority); test::Bridge bridge{interlock,0};
    auto required=port.minimum_audio_credits();
    CHECK(required.ok() && required.get()->bytes==sizeof(Ingress)+sizeof(Port)+100,32);
    auto h=issuer.claim(1,*required.get(),0,1);CHECK(h.ok() && interlock.activate_scope(7)==ok,33);
    Issuer short_issuer(7,{20000,100},1); Native short_native; Ingress short_in(token); Port short_port(short_in,short_native,{100,20});
    test::Verifier short_verifier; test::Authority short_authority(short_verifier,7,100000,0);
    Control short_safety(short_issuer,short_port,7,short_authority); test::Bridge short_bridge{short_safety,0};
    auto short_h=short_issuer.claim(1,*required.get(),0,1); CHECK(short_h.ok() && short_safety.activate_scope(7)==ok,42);
    CHECK(test::start(short_authority,short_bridge,token,*short_h.get(),1,{required.get()->bytes-1,20},1,0)==Status::resource_limit,34);
    CHECK(test::start(short_authority,short_bridge,token,*short_h.get(),1,*required.get(),2,0)!=ok && short_issuer.used()==*required.get(),43);
    CHECK(short_issuer.rollback_unbound(*short_h.get(),[]() noexcept {return ok;})==ok && short_issuer.used()==luma::resources::ResourceCredits{},44);
    CHECK(test::start(authority,bridge,token,*h.get(),1,*required.get(),1,0)==ok,35);
    words.fill(0x10000000U);CHECK(owned.publish(token,0,100,words)==ok && port.service(interlock,token)==ok,36);
    words.fill(0xf0000000U);CHECK(owned.publish(token,256,200,words)==ok && port.service(interlock,token)==ok,37);
    auto spectral=port.stream_snapshot(interlock,token,200,100);CHECK(spectral.ok() && spectral.get()->spectrum.valid,38);
    CHECK(interlock.request_audio_stop(7)==ok && port.stream_snapshot(interlock,token,200,100).status()==Status::conflict,39);
    native.stopped=true;CHECK(interlock.verify_audio_stopped(7)==Status::busy && issuer.used()==*required.get(),40);
    native.released=true;CHECK(interlock.verify_audio_stopped(7)==ok && issuer.used()==luma::resources::ResourceCredits{},41);
    std::printf("44 assertion groups; %u DFT bins; max component error %.6f; max energy error %.6f; sizes workspace=%zu spectrum=%zu features=%zu spectral=%zu ingress=%zu default=%zu\n",compares,max_bin,max_energy_error,sizeof(FftWorkspace),sizeof(AudioSpectrum),sizeof(AudioWindowFeatures),sizeof(SpectralWindow<ReferenceFft512>),sizeof(ingress),sizeof(AudioIngress<2>));
}
