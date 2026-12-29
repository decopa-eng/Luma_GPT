#include "luma/storage/preset_history_port.hpp"
#include "luma/storage/preset_store.hpp"
#include <cstdio>
using namespace luma::contracts;
using namespace luma::storage;
using H=PresetHistory<3>;
using F=HistoryFloor<3>;
using Cat=PresetCatalog<3>;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Independent byte-write fixture, not native flash or cryptographic trust.
struct Backend {
    H::Medium medium{};F::Medium floors{};
    const void* owner{};
    const void* scratch_owner{};
    unsigned reservations{},releases{},snapshots{};
    std::size_t reserved_bytes{};
    bool scratch_denied{},substitute_data{},substitute_after_floor{};
    void (*snapshot_hook)(void*) noexcept{};
    void* hook_context{};
    Status reserve_scratch(const void* p,std::size_t bytes) noexcept {
        if (owner!=p || scratch_owner) return Status::busy;
        if (scratch_denied) return Status::resource_limit;
        scratch_owner=p;reserved_bytes=bytes;++reservations;return ok;
    }
    void release_scratch(const void* p) noexcept {
        if (scratch_owner==p) {scratch_owner=nullptr;++releases;}
    }
    std::size_t budget=SIZE_MAX;
    unsigned data_writes{},selector_writes{},floor_writes{};
    bool writable=true,lose_data{},lose_selector{},lose_floor{},bad_data{},bad_selector{},bad_floor{};
    bool claim(const void* p) noexcept {if(owner) return false;owner=p;return true;}
    void release(const void* p) noexcept {if(owner==p) owner=nullptr;}
    template<class R> Status write(typename R::Bytes& dest,const typename R::Bytes& source) noexcept {
        if(!writable) return Status::busy;
        auto byte=[&](std::size_t i,std::uint8_t v) noexcept {
            if (!budget) return false;
            --budget;dest[i]=v;return true;
        };
        if(!byte(R::marker_offset,0)) return Status::timeout;
        for(std::size_t i=0;i<R::marker_offset;++i) if(!byte(i,source[i])) return Status::timeout;
        if(dest!=source || !R::inspect(dest,false).ok()) return Status::driver_fault;
        if(!byte(R::marker_offset,R::committed)) return Status::timeout;
        auto exact=source;exact[R::marker_offset]=R::committed;
        return dest==exact?ok:Status::driver_fault;
    }
    bool seed() noexcept {
        auto h=H::initialize(medium,77,300);auto f=F::initialize(floors,77);
        return h.ok() && f.ok() && write<H::Data>(medium.data[0],h.get()->data)==ok &&
            write<H::Selector>(medium.selectors[0],h.get()->selector)==ok && write<F::Record>(floors[0],f.get()->bytes)==ok;
    }
    Status snapshot(const void* p,H::Medium& m,H::Floor& floor) noexcept {
        if(owner!=p || scratch_owner!=p) return Status::unauthorized;
        ++snapshots;
        if (snapshot_hook) snapshot_hook(hook_context);
        auto f=F::recover(floors,77);if(!f.ok()) return f.status();
        m=medium;floor=f.get()->floor;return ok;
    }
    static void substitute(H::Data::Bytes& record) noexcept {
        // Same lineage/generation/high-water and valid CRC, different scene.
        record[H::Data::payload_offset+8+Cat::header_size+4+4]=201;
        const auto crc=storage_crc32(std::span<const std::uint8_t>(record).first(H::Data::crc_offset));
        for (unsigned i=0;i<4;++i) record[H::Data::crc_offset+i]=static_cast<std::uint8_t>(crc>>(8U*i));
    }
    Status write_data(const void* p,std::uint8_t slot,const H::Data::Bytes& b) noexcept {
        if(owner!=p || slot>=3) return Status::unauthorized;
        ++data_writes;auto s=write<H::Data>(medium.data[slot],b);
        if(s==ok && bad_data) medium.data[slot][H::Data::crc_offset]^=1U;
        if(s==ok && substitute_data) substitute(medium.data[slot]);
        return s==ok && lose_data?Status::timeout:s;
    }
    Status write_selector(const void* p,std::uint8_t slot,const H::Selector::Bytes& b) noexcept {
        if(owner!=p || slot>=2) return Status::unauthorized;
        ++selector_writes;auto s=write<H::Selector>(medium.selectors[slot],b);
        if(s==ok && bad_selector) medium.selectors[slot][H::Selector::crc_offset]^=1U;
        return s==ok && lose_selector?Status::timeout:s;
    }
    Status advance_floor(const void* p,H::Floor expected,H::Floor next) noexcept {
        if(owner!=p) return Status::unauthorized;
        auto plan=F::prepare(floors,expected,next);if(!plan.ok()) return plan.status();
        ++floor_writes;auto s=write<F::Record>(floors[plan.get()->slot],plan.get()->bytes);
        if(s==ok && bad_floor) floors[plan.get()->slot][F::Record::crc_offset]^=1U;
        if(s==ok && substitute_after_floor) {
            auto selected=H::recover(medium,next,300);
            if (!selected.ok()) return Status::driver_fault;
            substitute(medium.data[selected.get()->active]);
        }
        return s==ok && lose_floor?Status::timeout:s;
    }
};
using Port=PresetHistoryPort<3,Backend>;
using Store=PresetStore<3,Port>;
constexpr auto d=H::Data::marker_offset+2;
constexpr auto s=H::Selector::marker_offset+2;
constexpr auto f=F::Record::marker_offset+2;
constexpr H::Floor initial{77,1,1,1};
int main() {
    Port::Scratch scratch;
    Backend base;CHECK(base.seed(),1);auto seed=F::recover(base.floors,77);CHECK(seed.ok() && F::equal(seed.get()->floor,initial),2);
    ScenePreset scene{120,{1,2,3},{}};auto bytes=ScenePresetCodec::encode(scene,300);CHECK(bytes.ok(),3);
    auto other=scene;other.brightness=200;auto changed=ScenePresetCodec::encode(other,300);CHECK(changed.ok(),4);
    for(std::size_t cut=0;cut<d+s+f;++cut) {
        auto b=base;
        {Port p(b,scratch,77,300);Store store(p,1,300,1);CHECK(store.recover()==ok,5);auto st=store.stamp();CHECK(st.ok(),6);
         b.budget=cut;CHECK(store.create(*st.get(),*bytes.get()).status()==Status::timeout,7);
         CHECK(store.stamp().status()==Status::busy,8);}
        b.budget=SIZE_MAX;Port p(b,scratch,77,300);Store reboot(p,2,300,1);CHECK(reboot.recover()==ok,9);
        auto st=reboot.stamp();CHECK(st.ok() && st.get()->generation==(cut<d+s?1U:2U),10);
        auto floor=F::recover(b.floors,77);CHECK(floor.ok() && floor.get()->floor.generation==st.get()->generation,11);
        auto value=reboot.resolve(*st.get(),1);CHECK(value.ok()==(cut>=d+s),12);
        if(value.ok()) CHECK(*value.get()==*bytes.get(),13);
    }
    for(unsigned event=0;event<3;++event) {
        auto b=base;Port p(b,scratch,77,300);Store store(p,7,300,1);CHECK(store.recover()==ok,14);
        auto st=store.stamp();CHECK(st.ok(),15);
        b.lose_data=event==0;b.lose_selector=event==1;b.lose_floor=event==2;
        CHECK(store.create(*st.get(),*bytes.get()).status()==Status::timeout,16);
        CHECK(store.stamp().status()==Status::busy,17);
        b.lose_data=b.lose_selector=b.lose_floor=false;
        CHECK(store.recover()==ok,18);auto recovered=store.stamp();CHECK(recovered.ok() && recovered.get()->generation==(event==0?1U:2U),19);
    }
    for(unsigned event=0;event<3;++event) {
        auto b=base;Port p(b,scratch,77,300);Store store(p,3,300,1);CHECK(store.recover()==ok,20);
        auto st=store.stamp();CHECK(st.ok(),21);
        b.bad_data=event==0;b.bad_selector=event==1;b.bad_floor=event==2;
        CHECK(!store.create(*st.get(),*bytes.get()).ok() && store.stamp().status()==Status::busy,22);
        if(event==0) CHECK(b.selector_writes==0 && b.floor_writes==0,23);
        if(event==1) CHECK(b.floor_writes==0,24);
    }
    auto b=base;Port p(b,scratch,77,300);auto allow=[](H::Action) noexcept{return ok;};
    auto deny=[](H::Action) noexcept{return Status::unauthorized;};
    {Store store(p,10,300,1);CHECK(store.recover()==ok,25);Store competing(p,11,300,1);CHECK(competing.recover()==Status::unauthorized,26);
     Port second(b,scratch,77,300);Store other_owner(second,12,300,1);CHECK(other_owner.recover()==Status::unauthorized,27);
     CHECK(p.maintain(initial,H::Action::pin,allow)==Status::busy,28);
     auto st=store.stamp();CHECK(st.ok(),29);auto result=store.create(*st.get(),*bytes.get());CHECK(result.ok() && result.get()->id==1,30);
     auto n=result.get()->stamp;auto same=store.replace(n,1,*bytes.get());CHECK(same.ok() && same.get()->stamp==n && b.data_writes==1 && b.selector_writes==1 && b.floor_writes==1,31);
     CHECK(store.replace(*st.get(),1,*changed.get()).status()==Status::conflict,32);}
    const H::Floor first{77,2,2,2};CHECK(p.maintain(first,H::Action::pin,deny)==Status::unauthorized,33);
    unsigned checks=0;auto revoke=[&](H::Action) noexcept {return ++checks==1?ok:Status::unauthorized;};
    CHECK(p.maintain(first,H::Action::pin,revoke)==Status::unauthorized && b.selector_writes==1,34);
    CHECK(p.maintain(first,H::Action::pin,allow)==ok,35);
    CHECK(p.maintain(first,H::Action::release,allow)==Status::conflict,36);
    auto pin=H::recover(b.medium,{77,3,2,2},300);CHECK(pin.ok(),37);auto retained=b.medium.data[pin.get()->retained];
    {Store store(p,13,300,2);CHECK(store.recover()==ok,38);auto st=store.stamp();CHECK(st.ok(),39);
     auto del=store.erase(*st.get(),1);CHECK(del.ok(),40);auto next=store.create(del.get()->stamp,*changed.get());CHECK(next.ok() && next.get()->id==2,41);}
    const H::Floor latest{77,5,4,3};CHECK(b.medium.data[pin.get()->retained]==retained,42);
    CHECK(p.maintain(latest,H::Action::undo,allow)==ok,43);
    {Store store(p,14,300,4);CHECK(store.recover()==ok,44);auto st=store.stamp();CHECK(st.ok() && st.get()->generation==5,45);
     auto restored=store.resolve(*st.get(),1);CHECK(restored.ok() && *restored.get()==*bytes.get(),46);
     CHECK(!store.resolve(*st.get(),2).ok(),47);auto next=store.create(*st.get(),*changed.get());CHECK(next.ok() && next.get()->id==3,48);}
    CHECK(p.maintain({77,7,6,4},H::Action::release,allow)==ok,49);
    const auto old=b.medium;b.medium=base.medium;
    {Store store(p,15,300,1);CHECK(store.recover()==Status::conflict,50);}b.medium=old;
    {Store store(p,16,300,1);CHECK(store.recover()==ok,51);}
    auto pending=base;{Port q(pending,scratch,77,300);Store store(q,1,300,1);CHECK(store.recover()==ok,52);auto st=store.stamp();CHECK(st.ok(),53);
      pending.lose_selector=true;CHECK(store.create(*st.get(),*bytes.get()).status()==Status::timeout,54);}
    pending.lose_selector=false;pending.writable=false;
    {Port q(pending,scratch,77,300);Store store(q,2,300,1);CHECK(store.recover()==Status::busy,55);pending.writable=true;CHECK(store.recover()==ok,56);}
    auto stale=base;Port q(stale,scratch,77,300);int token=0;CHECK(q.claim(&token),57);Cat::Bytes current{};std::uint64_t generation{};
    CHECK(q.read(&token,current,generation)==ok,58);
    auto rogue=H::prepare(stale.medium,initial,1,H::Action::pin,nullptr,300);CHECK(rogue.ok(),59);
    CHECK(stale.write_selector(&q,rogue.get()->selector_slot,rogue.get()->selector)==ok,60);
    auto id=Cat::create(current,*bytes.get(),300);CHECK(id.ok(),61);
    CHECK(q.commit(&token,generation,current)==Status::conflict && stale.data_writes==0,62);q.release(&token);
    CHECK(q.read(&token,current,generation)==Status::unauthorized,63);
    auto wrong=base;Port foreign(wrong,scratch,78,300);Store wrong_store(foreign,1,300,1);CHECK(wrong_store.recover()==Status::conflict,64);
    CHECK(!F::prepare(base.floors,initial,{77,3,2,2}).ok(),65);
    CHECK(!F::prepare(base.floors,initial,{77,2,1,2}).ok(),66);
    // Exhaust cuts on the remaining real Store and detached retention paths.
    auto seed_one=base;
    {Port q(seed_one,scratch,77,300);Store st(q,20,300,1);CHECK(st.recover()==ok,67);auto stamp=st.stamp();CHECK(stamp.ok(),68);CHECK(st.create(*stamp.get(),*bytes.get()).ok(),69);}
    std::size_t extra_cuts=0;
    auto cuts=[&](const Backend& start,H::Floor before,H::Action action,bool edit,bool erase) noexcept {
        const auto limit=(edit || action==H::Action::undo?d:0)+s+f;
        auto selected=H::recover(start.medium,before,300);if (!selected.ok()) return false;
        for(std::size_t cut=0;cut<limit;++cut) {
            auto trial=start;trial.budget=cut;
            if(edit) {
                Port q(trial,scratch,77,300);Store st(q,21,300,1);if(st.recover()!=ok) return false;
                auto stamp=st.stamp();if(!stamp.ok()) return false;
                auto r=erase?st.erase(*stamp.get(),1):st.replace(*stamp.get(),1,*changed.get());
                if(r.status()!=Status::timeout || st.stamp().status()!=Status::busy) return false;
            } else {Port q(trial,scratch,77,300);if(q.maintain(before,action,allow)!=Status::timeout) return false;}
            trial.budget=SIZE_MAX;Port q(trial,scratch,77,300);Store st(q,22,300,1);
            if(st.recover()!=ok) return false;
            auto floor=F::recover(trial.floors,77);auto stamp=st.stamp();
            const bool committed=cut>=limit-f;
            if(!floor.ok() || !stamp.ok() || floor.get()->floor.sequence!=before.sequence+(committed?1U:0U) ||
                stamp.get()->generation!=before.generation+(committed && (edit || action==H::Action::undo)?1U:0U)) return false;
            const auto& original=selected.get()->retained==H::none?start.medium.data[selected.get()->active]:start.medium.data[selected.get()->retained];
            const auto slot=selected.get()->retained==H::none?selected.get()->active:selected.get()->retained;
            if(trial.medium.data[slot]!=original) return false;
            ++extra_cuts;
        }
        return true;
    };
    CHECK(cuts(seed_one,first,H::Action::save,true,false),70);
    CHECK(cuts(seed_one,first,H::Action::save,true,true),71);
    CHECK(cuts(seed_one,first,H::Action::pin,false,false),72);
    {Port q(seed_one,scratch,77,300);CHECK(q.maintain(first,H::Action::pin,allow)==ok,73);Store st(q,23,300,2);CHECK(st.recover()==ok,74);auto stamp=st.stamp();CHECK(stamp.ok(),75);CHECK(st.erase(*stamp.get(),1).ok(),76);}
    CHECK(cuts(seed_one,{77,4,3,2},H::Action::undo,false,false),77);
    CHECK(cuts(seed_one,{77,4,3,2},H::Action::release,false,false),78);
    // Independent floor journal initial cut and corruption/foreign domain.
    for(std::size_t cut=0;cut<f;++cut) {
        Backend trial;auto plan=F::initialize(trial.floors,77);CHECK(plan.ok(),79);trial.budget=cut;
        CHECK(trial.write<F::Record>(trial.floors[0],plan.get()->bytes)==Status::timeout && !F::recover(trial.floors,77).ok(),80);
    }
    CHECK(!F::recover(base.floors,78).ok() && !F::initialize(base.floors,77).ok(),81);
    auto corrupt=base.floors;corrupt[0][F::Record::crc_offset]^=1U;CHECK(!F::recover(corrupt,77).ok(),82);
    corrupt=base.floors;corrupt[1]=corrupt[0];CHECK(!F::recover(corrupt,77).ok(),83);
    // Differential oracle: all subsets of four issued IDs, at each of five
    // watermarks, using the previous validated lookup rule independently.
    std::size_t comparisons=0;
    for(unsigned high=1;high<=5;++high) for(unsigned lhs=0;lhs<16;++lhs) for(unsigned rhs=0;rhs<16;++rhs) {
        auto build=[&](unsigned mask,unsigned limit) noexcept {
            auto c=Cat::empty();
            for(unsigned n=1;n<limit;++n) {
                if(!Cat::create(c,*bytes.get(),300).ok()) return Cat::Bytes{};
                if(!(mask&(1U<<(n-1U))) && Cat::erase(c,n,300)!=ok) return Cat::Bytes{};
            }
            return c;
        };
        // Capacity 3: build() can refuse full cases; malformed inputs must
        // be rejected exactly as the independent full-inspection oracle.
        auto l=build(lhs,high);auto r=build(rhs,5);
        auto lm=Cat::inspect(l,300);auto rm=Cat::inspect(r,300);
        auto status=lm.ok()?rm.status():lm.status();
        if(lm.ok() && rm.ok()) {
            status=ok;
            if(rm.get()->next_id<lm.get()->next_id) status=Status::conflict;
            for(std::size_t k=0;k<rm.get()->count;++k) {
                auto id=Cat::id_at(r,k,300);if(!id.ok()) return 84;
                if(*id.get()<lm.get()->next_id && !Cat::lookup_encoded(l,*id.get(),300).ok()) status=Status::conflict;
            }
        }
        auto validated=Cat::validate_save(l,r,300);CHECK(validated.status()==status,84);
        if(validated.ok()) CHECK(validated.get()->count==rm.get()->count && validated.get()->next_id==rm.get()->next_id,85);
        ++comparisons;
    }
    // Explicit scratch denial and sharing must not touch storage or retain
    // a failed lease. Separate backend claims can share one serial workspace.
    auto a=base;auto z=base;Port first_port(a,scratch,77,300);Port second_port(z,scratch,77,300);
    int ta=1,tz=2;CHECK(first_port.claim(&ta) && second_port.claim(&tz),86);
    Cat::Bytes output{};std::uint64_t g=99;
    a.scratch_denied=true;auto unchanged=output;const auto reads=a.snapshots;
    CHECK(first_port.read(&ta,output,g)==Status::resource_limit && output==unchanged && g==99 && a.snapshots==reads,87);
    CHECK(!a.scratch_owner && a.reservations==a.releases,88);a.scratch_denied=false;
    struct Probe {Port& p;const void* token;Status result{Status::invalid};};
    Probe probe{second_port,&tz};a.hook_context=&probe;
    a.snapshot_hook=[](void* raw) noexcept {
        auto& q=*static_cast<Probe*>(raw);Cat::Bytes ignored{};std::uint64_t ignored_g{};
        q.result=q.p.read(q.token,ignored,ignored_g);
    };
    const auto other_reads=z.snapshots;
    CHECK(first_port.read(&ta,output,g)==ok && probe.result==Status::busy && z.snapshots==other_reads,89);
    a.snapshot_hook=nullptr;
    CHECK(second_port.read(&tz,output,g)==ok && g==1 && a.reserved_bytes==sizeof(Port::Scratch) && z.reserved_bytes==sizeof(Port::Scratch),90);
    CHECK(!a.scratch_owner && !z.scratch_owner && a.reservations==a.releases && z.reservations==z.releases,91);
    auto wrong_bytes=output;wrong_bytes[0]=0;
    CHECK(first_port.matches(&ta,1,wrong_bytes)==Status::conflict && a.reservations==a.releases,92);
    CHECK(first_port.read(&ta,output,g)==ok,93);auto fresh=Cat::create(output,*bytes.get(),300);CHECK(fresh.ok(),94);
    a.scratch_denied=true;CHECK(first_port.commit(&ta,g,output)==Status::resource_limit && a.data_writes==0 && a.reservations==a.releases,95);
    a.scratch_denied=false;CHECK(first_port.commit(&ta,g,output)==Status::conflict,96);
    first_port.release(&ta);second_port.release(&tz);
    a.scratch_denied=true;CHECK(first_port.maintain(initial,H::Action::pin,allow)==Status::resource_limit && !a.owner && !a.scratch_owner,97);
    a.scratch_denied=false;CHECK(first_port.maintain(initial,H::Action::pin,allow)==ok && !a.owner && !a.scratch_owner && a.reservations==a.releases,98);
    // Exact readback is necessary even for otherwise valid committed records.
    // Direct port calls isolate its own ACK checks from PresetStore::matches.
    for (unsigned event=0;event<2;++event) {
        auto trial=base;Port port(trial,scratch,77,300);int token2=0;
        CHECK(port.claim(&token2),99);Cat::Bytes edit{};std::uint64_t gen{};
        CHECK(port.read(&token2,edit,gen)==ok && Cat::create(edit,*bytes.get(),300).ok(),100);
        trial.substitute_data=event==0;trial.substitute_after_floor=event==1;
        const auto result=port.commit(&token2,gen,edit);
        if (event==0) CHECK(result==Status::conflict && trial.selector_writes==0 && trial.floor_writes==0,101);
        else {
            CHECK(result==Status::conflict && trial.selector_writes==1 && trial.floor_writes==1,102);
            auto selected=H::read(trial.medium,{77,2,2,2},300);
            CHECK(selected.ok() && *selected.get()!=edit,103);
        }
        CHECK(!trial.scratch_owner && trial.reservations==trial.releases,104);
        port.release(&token2);
    }
    std::printf("scratch: %zu B, reservations balanced\n",sizeof(Port::Scratch));
    std::printf("save oracle: %zu differential pairs\n",comparisons);
    std::printf("history port: 104 groups, %zu transaction cuts + %zu floor initialization cuts, port=%zu store=%zu floor medium=%zu B\n",d+s+f+extra_cuts,f,sizeof(Port),sizeof(Store),sizeof(F::Medium));
}
