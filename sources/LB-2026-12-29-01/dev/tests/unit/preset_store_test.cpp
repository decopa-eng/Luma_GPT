#include "luma/storage/preset_store.hpp"
#include "luma/simulator/virtual_storage.hpp"
#include <cstdio>
using namespace luma::contracts;
using namespace luma::storage;
using Cat=PresetCatalog<3>;
using V=luma::simulator::VirtualStorage<Cat::byte_size>;
using Rec=V::Record;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Trusted host port fixture: no native flash or image selector claims.
struct Port {
    V::Medium medium{};
    const void* owner{};
    std::uint64_t protected_generation{};
    std::size_t budget{V::write_count};
    bool lost_ack{},bad_readback{},corrupt_stage{};
    unsigned writes{},reads{};
    bool claim(const void* who) noexcept {if(owner) return false;owner=who;return true;}
    void release(const void* who) noexcept {if(owner==who) owner=nullptr;}
    Status read(const void* who,Cat::Bytes& data,std::uint64_t& g) noexcept {
        if(owner!=who) return Status::unauthorized;
        ++reads;auto s=V::recover(medium,1);if(!s.ok()) return s.status();
        if(s.get()->metadata.length!=data.size()) return Status::invalid;
        g=s.get()->metadata.generation;
        for(std::size_t i=0;i<data.size();++i)data[i]=medium[s.get()->slot][Rec::payload_offset+i];
        return ok;
    }
    Status commit(const void* who,std::uint64_t expected,const Cat::Bytes& data) noexcept {
        if(owner!=who) return Status::unauthorized;
        auto s=V::recover(medium,1);if(!s.ok()) return s.status();
        if(s.get()->metadata.generation!=expected) return Status::conflict;
        auto target=Rec::inspect(medium[1-s.get()->slot],true);
        if(protected_generation && s.get()->metadata.generation!=protected_generation) {
            if(!target.ok() || target.get()->generation!=protected_generation) return Status::driver_fault;
            return Status::busy;
        }
        ++writes;auto result=V::save(medium,1,data,budget,corrupt_stage);
        return result==ok && lost_ack?Status::timeout:result;
    }
    Status matches(const void* who,std::uint64_t expected,const Cat::Bytes& data) noexcept {
        if(owner!=who) return Status::unauthorized;
        auto s=V::recover(medium,1);if(!s.ok()) return s.status();
        if(bad_readback || s.get()->metadata.generation!=expected || s.get()->metadata.length!=data.size()) return Status::driver_fault;
        for(std::size_t i=0;i<data.size();++i)if(medium[s.get()->slot][Rec::payload_offset+i]!=data[i])return Status::driver_fault;
        return ok;
    }
    bool seed(std::uint64_t generation) noexcept {
        auto data=Cat::empty();medium={};
        if(Rec::encode(medium[0],generation,1,data)!=ok)return false;
        medium[0][Rec::marker_offset]=Rec::committed;return true;
    }
};
using Store=PresetStore<3,Port>;
static_assert(!std::is_copy_constructible_v<Store> && !std::is_move_constructible_v<Store>);
int main(){
    ScenePreset p{120,{1,2,3},{}};auto scene=ScenePresetCodec::encode(p,300);CHECK(scene.ok(),1);
    auto changed=p;changed.brightness=200;auto scene2=ScenePresetCodec::encode(changed,300);CHECK(scene2.ok(),2);
    Port port;CHECK(port.seed(7),3);
    Store store(port,11,300,7);Store duplicate(port,12,300,7);
    CHECK(duplicate.recover()==Status::unauthorized && store.recover()==ok,4);
    CHECK(store.recover()==Status::conflict,5);
    auto s=store.stamp();CHECK(s.ok() && (*s.get()==CatalogStamp{11,7}),6);
    auto old=*s.get();auto before=port.medium;auto reads=port.reads;
    CHECK(store.create({12,7},*scene.get()).status()==Status::conflict && port.reads==reads && port.medium==before,7);
    CHECK(store.create({11,6},*scene.get()).status()==Status::conflict && port.reads==reads,8);
    auto bad=*scene.get();bad[4]=0;CHECK(store.create(old,bad).status()==Status::invalid && port.writes==0 && port.medium==before,9);
    auto create=store.create(old,*scene.get());CHECK(create.ok() && create.get()->id==1 && (create.get()->stamp==CatalogStamp{11,8}),10);
    CHECK(store.resolve(old,1).status()==Status::conflict,11);
    auto current=create.get()->stamp;auto selected=store.resolve(current,1);CHECK(selected.ok() && *selected.get()==*scene.get(),12);
    auto decoded=ScenePresetCodec::decode(*selected.get(),300);CHECK(decoded.ok() && !decoded.get()->patch().power,13);
    port.protected_generation=7;before=port.medium;
    CHECK(store.replace(current,1,*scene2.get()).status()==Status::busy && port.medium==before,14);
    CHECK(store.resolve(current,1).status()==Status::busy && store.stamp().status()==Status::busy,15);
    CHECK(store.recover()==ok,16);port.protected_generation=0;
    port.lost_ack=true;CHECK(store.replace(current,1,*scene2.get()).status()==Status::timeout,17);
    CHECK(store.resolve(current,1).status()==Status::busy && store.stamp().status()==Status::busy,18);
    port.lost_ack=false;CHECK(store.recover()==ok,19);
    auto recovered=store.stamp();CHECK(recovered.ok() && (recovered.get()->generation==9),20);
    current=*recovered.get();auto newer=store.resolve(current,1);CHECK(newer.ok() && *newer.get()==*scene2.get(),21);
    port.bad_readback=true;CHECK(store.erase(current,1).status()==Status::driver_fault && store.stamp().status()==Status::busy,22);
    port.bad_readback=false;CHECK(store.recover()==ok,23);auto erased=store.stamp();CHECK(erased.ok() && erased.get()->generation==10,24);
    CHECK(store.resolve(*erased.get(),1).status()==Status::invalid,25);
    auto next=store.create(*erased.get(),*scene.get());CHECK(next.ok() && next.get()->id==2,26);
    auto acknowledged=port.medium;CHECK(port.seed(10),27);
    CHECK(store.resolve(next.get()->stamp,2).status()==Status::conflict && store.recover()==Status::conflict,28);
    port.medium=acknowledged;CHECK(store.recover()==ok,29);
    // Fresh owner with externally supplied floor refuses old generations.
    Port cold;CHECK(cold.seed(4),30);{Store first(cold,1,300,5);CHECK(first.recover()==Status::conflict,31);}
    {Store first(cold,2,300,4);CHECK(first.recover()==ok,32);}CHECK(cold.owner==nullptr,33);
    Port empty;Store no_data(empty,1,300,0);CHECK(no_data.recover()==Status::driver_fault && empty.medium==V::Medium{},34);
    Port terminal;CHECK(terminal.seed(UINT64_MAX),35);Store final(terminal,1,300,0);CHECK(final.recover()==ok,36);
    auto last=final.stamp();CHECK(last.ok() && final.create(*last.get(),*scene.get()).status()==Status::resource_limit && terminal.writes==0,37);
    for(std::size_t cut=0;cut<V::write_count;++cut){
        Port trial;CHECK(trial.seed(1),38);Store owner(trial,1,300,1);CHECK(owner.recover()==ok,39);
        auto t=owner.stamp();CHECK(t.ok(),40);trial.budget=cut;auto orig=trial.medium[0];
        CHECK(owner.create(*t.get(),*scene.get()).status()==Status::timeout && trial.medium[0]==orig,41);
        CHECK(owner.stamp().status()==Status::busy && owner.recover()==ok,42);
        auto recovered_stamp=owner.stamp();CHECK(recovered_stamp.ok() && *recovered_stamp.get()==*t.get(),43);
        trial.budget=V::write_count;auto retry=owner.create(*t.get(),*scene.get());CHECK(retry.ok() && retry.get()->id==1,44);
    }
    Port corrupt;CHECK(corrupt.seed(1),45);Store owner(corrupt,1,300,1);CHECK(owner.recover()==ok,46);
    auto t=owner.stamp();CHECK(t.ok(),47);corrupt.corrupt_stage=true;
    CHECK(owner.create(*t.get(),*scene.get()).status()==Status::driver_fault && owner.recover()==ok,48);
    auto now=owner.stamp();CHECK(now.ok() && *now.get()==*t.get(),49);
    // Same generation, different valid data with recomputed outer CRC must veto.
    Port swapped;CHECK(swapped.seed(1),50);Store swap_owner(swapped,1,300,1);CHECK(swap_owner.recover()==ok,51);
    auto swap_stamp=swap_owner.stamp();CHECK(swap_stamp.ok(),52);
    auto swap_created=swap_owner.create(*swap_stamp.get(),*scene.get());CHECK(swap_created.ok(),53);
    auto altered=Cat::empty();auto id=Cat::create(altered,*scene2.get(),300);CHECK(id.ok() && Rec::encode(swapped.medium[1],2,1,altered)==ok,54);swapped.medium[1][Rec::marker_offset]=Rec::committed;
    CHECK(swap_owner.resolve(swap_created.get()->stamp,1).status()==Status::conflict && swap_owner.recover()==Status::conflict,55);
    Port missing;CHECK(missing.seed(1),56);Store missing_owner(missing,1,300,1);CHECK(missing_owner.recover()==ok,57);
    auto ms=missing_owner.stamp();CHECK(ms.ok(),58);missing.protected_generation=99;auto saved=missing.medium;
    CHECK(missing_owner.create(*ms.get(),*scene.get()).status()==Status::driver_fault && missing.medium==saved,59);
    Port wrong;CHECK(wrong.seed(1),60);Store wrong_owner(wrong,1,300,1);CHECK(wrong_owner.recover()==ok,61);
    auto ws=wrong_owner.stamp();CHECK(ws.ok(),62);wrong.lost_ack=true;
    CHECK(wrong_owner.create(*ws.get(),*scene.get()).status()==Status::timeout,63);
    auto other=Cat::empty();auto other_id=Cat::create(other,*scene2.get(),300);CHECK(other_id.ok(),64);
    CHECK(Rec::encode(wrong.medium[1],2,1,other)==ok,65);wrong.medium[1][Rec::marker_offset]=Rec::committed;
    CHECK(wrong_owner.recover()==Status::conflict && wrong_owner.stamp().status()==Status::busy,66);
    // Equal canonical content must not consume a generation or protected slot.
    Port wear;CHECK(wear.seed(1),67);Store wear_owner(wear,91,300,1);CHECK(wear_owner.recover()==ok,68);
    auto wear_stamp=wear_owner.stamp();CHECK(wear_stamp.ok(),69);
    auto initial=wear_owner.create(*wear_stamp.get(),*scene.get());CHECK(initial.ok(),70);
    const auto version=initial.get()->stamp;const auto saved_medium=wear.medium;const auto writes=wear.writes;
    wear.protected_generation=1;wear.lost_ack=true;wear.bad_readback=true;
    auto identical=wear_owner.replace(version,1,*scene.get());
    CHECK(identical.ok() && identical.get()->id==1 && identical.get()->stamp==version && wear.writes==writes && wear.medium==saved_medium,71);
    auto legacy=*scene.get();legacy[2]=1;legacy[3]=68;
    auto same_v1=wear_owner.replace(version,1,std::span<const std::uint8_t>(legacy).first(68));
    CHECK(same_v1.ok() && same_v1.get()->stamp==version && wear.writes==writes && wear.medium==saved_medium,72);
    auto resolved=wear_owner.resolve(version,1);CHECK(resolved.ok() && *resolved.get()==*scene.get(),73);
    CHECK(wear_owner.replace(*wear_stamp.get(),1,*scene.get()).status()==Status::conflict && wear.writes==writes,74);
    CHECK(wear_owner.replace(version,2,*scene.get()).status()==Status::invalid && wear.writes==writes,75);
    CHECK(wear_owner.replace(version,1,bad).status()==Status::invalid && wear.writes==writes,76);
    CHECK(wear_owner.replace(version,1,*scene2.get()).status()==Status::busy && wear_owner.stamp().status()==Status::busy,77);
    CHECK(wear_owner.replace(version,1,*scene.get()).status()==Status::busy,78);
    wear.protected_generation=0;wear.lost_ack=false;wear.bad_readback=false;
    CHECK(wear_owner.recover()==ok,79);
    for (unsigned n=0;n<1024;++n) {
        auto repeat=wear_owner.replace(version,1,*scene.get());
        CHECK(repeat.ok() && repeat.get()->stamp==version && wear.writes==writes && wear.medium==saved_medium,80);
    }
    auto actual=wear_owner.replace(version,1,*scene2.get());
    CHECK(actual.ok() && actual.get()->stamp.generation==version.generation+1 && wear.writes==writes+1,81);
    auto after_change=wear_owner.resolve(actual.get()->stamp,1);CHECK(after_change.ok() && *after_change.get()==*scene2.get(),82);
    // At terminal generation even a no-op edit remains conservatively refused.
    Port exhausted;CHECK(exhausted.seed(UINT64_MAX-1),83);Store ex(exhausted,1,300,0);CHECK(ex.recover()==ok,84);
    auto ex_stamp=ex.stamp();CHECK(ex_stamp.ok(),85);auto ex_create=ex.create(*ex_stamp.get(),*scene.get());CHECK(ex_create.ok(),86);
    CHECK(ex.replace(ex_create.get()->stamp,1,*scene.get()).status()==Status::resource_limit && exhausted.writes==1,87);
    std::printf("preset store: 87 groups, %zu write cuts, 1024 repeated no-op saves, owner=%zu B, stamp=%zu B, receipt=%zu B\n",V::write_count,sizeof(Store),sizeof(CatalogStamp),sizeof(CatalogReceipt));
}
