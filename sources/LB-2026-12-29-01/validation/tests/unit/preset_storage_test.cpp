#include "luma/contracts/scene_preset.hpp"
#include "luma/simulator/virtual_storage.hpp"
#include <cstdio>
using namespace luma::contracts;
using Codec=ScenePresetCodec;
using Store=luma::simulator::VirtualStorage<Codec::v2_size>;
using Record=Store::Record;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
constexpr auto ok=Status::ok;
// Host composition only. The outer record schema stays constant while its
// payload evolves; this is not OTA-protected generation selection.
auto read(const Store::Medium& medium) noexcept {
    auto s=Store::recover(medium,1);
    if(!s.ok()) return Result<ScenePreset>::failure(s.status());
    return Codec::decode(std::span<const std::uint8_t>(medium[s.get()->slot]).subspan(Record::payload_offset,s.get()->metadata.length),300);
}
Status import(Store::Medium& medium,std::span<const std::uint8_t> bytes,std::size_t budget,bool corrupt=false) noexcept {
    auto staged=Codec::canonicalize(bytes,300);
    if(!staged.ok()) return staged.status();
    return Store::save(medium,1,*staged.get(),budget,corrupt);
}
int main() {
    ScenePreset old{100,{1,2,3},{EffectId::gradient,1,{0,0,255}}};
    auto e=Codec::encode(old,300);CHECK(e.ok(),1);
    auto v1=*e.get();v1[2]=1;v1[3]=68;
    Store::Medium medium{};CHECK(Record::encode(medium[0],7,1,std::span<const std::uint8_t>(v1).first(68))==ok,2);medium[0][Record::marker_offset]=Record::committed;
    auto p=read(medium);CHECK(p.ok() && *p.get()==old,3);
    auto new_scene=old;new_scene.brightness=200;new_scene.effect.layout={Geometry::strip,2,{{{0,10,2,false,false},{20,10,1,true,false}}}};
    new_scene.effect.second_style=SegmentStyle{EffectId::gradient,1,{},{},0,0,{2,{{{0,{255,0,0}},{65535,{0,255,0}},{},{}}}}};
    auto n=Codec::encode(new_scene,300);CHECK(n.ok(),4);
    const auto original=medium;
    auto invalid=*n.get();invalid[68]=3;
    CHECK(import(medium,invalid,Store::write_count)==Status::invalid && medium==original,5);
    for(std::size_t cut=0;cut<Store::write_count;++cut) {
        auto trial=original;
        CHECK(import(trial,*n.get(),cut)==Status::timeout && trial[0]==original[0],6);
        auto r=read(trial);CHECK(r.ok() && *r.get()==old,7);
    }
    auto corrupt=original;CHECK(import(corrupt,*n.get(),Store::write_count,true)==Status::driver_fault && corrupt[0]==original[0],8);
    auto r=read(corrupt);CHECK(r.ok() && *r.get()==old,9);
    CHECK(import(medium,*n.get(),Store::write_count)==ok && medium[0]==original[0],10);
    auto selected=Store::recover(medium,1);CHECK(selected.ok() && selected.get()->metadata.generation==8 && selected.get()->metadata.length==104,11);
    auto after=read(medium);CHECK(after.ok() && *after.get()==new_scene,12);
    // Migration itself is an ordinary save with unchanged typed scene.
    auto migrate=original;CHECK(import(migrate,std::span<const std::uint8_t>(v1).first(68),Store::write_count)==ok && migrate[0]==original[0],13);
    auto q=read(migrate);CHECK(q.ok() && *q.get()==old && migrate[1][Record::payload_offset+2]==2,14);
    std::printf("preset storage: %zu torn-write cuts, 14 groups, medium=%zu bytes, record=%zu bytes\n",Store::write_count,sizeof(Store::Medium),sizeof(Record::Bytes));
}
