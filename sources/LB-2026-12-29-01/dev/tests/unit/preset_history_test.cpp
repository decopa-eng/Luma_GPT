#include "luma/storage/preset_history.hpp"
#include <cstdio>
using namespace luma::contracts;
using H=luma::storage::PresetHistory<3>;
using Cat=PresetCatalog<3>;
using A=H::Action;
constexpr auto ok=Status::ok;
constexpr H::Floor initial{77,1,1,1};
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Independent byte-write fault fixture. NOT native flash or secure floor.
template<class Record>
Status write(typename Record::Bytes& dest,typename Record::Bytes source,std::size_t& budget) noexcept {
    auto byte=[&](std::size_t i,std::uint8_t v) noexcept {
        if (!budget) return false;
        --budget;dest[i]=v;return true;
    };
    if (!byte(Record::marker_offset,0)) return Status::timeout;
    for (std::size_t i=0;i<Record::marker_offset;++i) if (!byte(i,source[i])) return Status::timeout;
    if (dest!=source || !Record::inspect(dest,false).ok()) return Status::driver_fault;
    if (!byte(Record::marker_offset,Record::committed)) return Status::timeout;
    source[Record::marker_offset]=Record::committed;
    return dest==source && Record::inspect(dest,true).ok()?ok:Status::driver_fault;
}
constexpr auto data_writes=H::Data::marker_offset+2;
constexpr auto selector_writes=H::Selector::marker_offset+2;
Status execute(H::Medium& m,const H::Plan& plan,H::Floor floor,std::size_t budget) noexcept {
    if (plan.expected_sequence) {
        auto current=H::recover(m,floor,300);
        if (!current.ok()) return current.status();
        if (current.get()->floor.sequence!=plan.expected_sequence) return Status::conflict;
        if (plan.selector_slot==current.get()->selector || plan.data_slot==current.get()->active ||
            (plan.data_slot!=H::none && plan.data_slot==current.get()->retained)) return Status::conflict;
    }
    if (plan.data_slot!=H::none) {
        if (auto s=write<H::Data>(m.data[plan.data_slot],plan.data,budget);s!=ok) return s;
    }
    return write<H::Selector>(m.selectors[plan.selector_slot],plan.selector,budget);
}
int main() {
    H::Medium m{};CHECK(!H::recover(m,initial,300).ok(),1);
    auto init=H::initialize(m,77,300);CHECK(init.ok(),2);
    for (std::size_t cut=0;cut<data_writes+selector_writes;++cut) {
        auto trial=m;CHECK(execute(trial,*init.get(),initial,cut)==Status::timeout,3);
        CHECK(!H::recover(trial,initial,300).ok(),4);
    }
    CHECK(execute(m,*init.get(),initial,data_writes+selector_writes)==ok,5);
    auto state=H::recover(m,initial,300);CHECK(state.ok() && state.get()->floor.next_id==1,6);
    CHECK(!H::initialize(m,77,300).ok(),7);
    CHECK(!H::recover(m,{78,1,1,1},300).ok() && !H::recover(m,{77,2,1,1},300).ok(),8);
    CHECK(!H::recover(m,{77,1,2,1},300).ok() && !H::recover(m,{77,1,1,2},300).ok(),9);
    ScenePreset p{120,{1,2,3},{}};auto bytes=ScenePresetCodec::encode(p,300);CHECK(bytes.ok(),10);
    auto c=Cat::empty();auto id=Cat::create(c,*bytes.get(),300);CHECK(id.ok() && *id.get()==1,11);
    auto save=H::prepare(m,initial,1,A::save,&c,300);CHECK(save.ok(),12);
    CHECK(!H::prepare(m,initial,2,A::save,&c,300).ok(),13);
    unsigned cuts=0;
    auto exercise=[&](const H::Plan& plan,const Cat::Bytes& before,const Cat::Bytes& after) noexcept {
        auto old=H::recover(m,initial,300);if (!old.ok()) return false;
        const auto n=selector_writes+(plan.data_slot==H::none?0:data_writes);
        for (std::size_t cut=0;cut<n;++cut) {
            auto trial=m;if (execute(trial,plan,initial,cut)!=Status::timeout) return false;
            auto recovered=H::recover(trial,initial,300);auto content=H::read(trial,initial,300);
            if (!recovered.ok() || !content.ok() || recovered.get()->floor.sequence!=old.get()->floor.sequence ||
                *content.get()!=before || trial.data[old.get()->active]!=m.data[old.get()->active] ||
                (old.get()->retained!=H::none && trial.data[old.get()->retained]!=m.data[old.get()->retained])) return false;
            ++cuts;
        }
        if (execute(m,plan,initial,n)!=ok) return false;
        auto recovered=H::recover(m,initial,300);auto content=H::read(m,initial,300);
        return recovered.ok() && content.ok() && recovered.get()->floor.sequence==old.get()->floor.sequence+1 && *content.get()==after;
    };
    CHECK(exercise(*save.get(),Cat::empty(),c),14);
    CHECK(execute(m,*save.get(),initial,data_writes+selector_writes)==Status::conflict,15);
    auto pin=H::prepare(m,initial,2,A::pin,nullptr,300);CHECK(pin.ok() && pin.get()->data_slot==H::none,16);
    CHECK(exercise(*pin.get(),c,c),17);
    auto pinned=H::recover(m,initial,300);CHECK(pinned.ok() && pinned.get()->retained==pinned.get()->active && pinned.get()->retained_generation==2,18);
    CHECK(H::prepare(m,initial,3,A::pin,nullptr,300).status()==Status::busy,19);
    auto old=c;const auto retained_slot=pinned.get()->retained;const auto retained_record=m.data[retained_slot];
    CHECK(Cat::erase(c,1,300)==ok,20);auto id2=Cat::create(c,*bytes.get(),300);CHECK(id2.ok() && *id2.get()==2,21);
    auto newer=H::prepare(m,initial,3,A::save,&c,300);CHECK(newer.ok() && newer.get()->data_slot!=retained_slot,22);
    CHECK(exercise(*newer.get(),old,c) && m.data[retained_slot]==retained_record,23);
    CHECK(H::prepare(m,initial,4,A::save,&old,300).status()==Status::conflict,24);
    auto illegal=c;CHECK(Cat::restore(illegal,old,300)==ok,25);
    CHECK(H::prepare(m,initial,4,A::save,&illegal,300).status()==Status::conflict,26);
    auto undo=H::prepare(m,initial,4,A::undo,nullptr,300);CHECK(undo.ok() && undo.get()->data_slot!=retained_slot,27);
    CHECK(exercise(*undo.get(),c,illegal) && m.data[retained_slot]==retained_record,28);
    auto restored=H::recover(m,initial,300);CHECK(restored.ok() && restored.get()->floor.generation==4 && restored.get()->floor.next_id==3,29);
    CHECK(!Cat::lookup(illegal,2,300).ok() && Cat::lookup(illegal,1,300).ok(),30);
    auto id3=Cat::create(illegal,*bytes.get(),300);CHECK(id3.ok() && *id3.get()==3,31);
    auto again=H::prepare(m,initial,5,A::save,&illegal,300);CHECK(again.ok(),32);
    auto before=H::read(m,initial,300);CHECK(before.ok() && exercise(*again.get(),*before.get(),illegal),33);
    auto now=H::recover(m,initial,300);CHECK(now.ok() && now.get()->floor.next_id==4 && now.get()->floor.generation==5,34);
    CHECK(!H::recover(m,{77,7,5,4},300).ok(),35);
    auto corrupt=m;corrupt.data[now.get()->active][H::Data::crc_offset]^=1U;
    CHECK(!H::recover(corrupt,initial,300).ok(),36);
    corrupt=m;corrupt.data[retained_slot][H::Data::crc_offset]^=1U;
    CHECK(!H::recover(corrupt,initial,300).ok(),37);
    corrupt=m;corrupt.selectors[now.get()->selector][H::Selector::crc_offset]^=1U;
    CHECK(!H::recover(corrupt,initial,300).ok(),38);
    corrupt=m;corrupt.selectors[1U-now.get()->selector]=corrupt.selectors[now.get()->selector];
    CHECK(!H::recover(corrupt,initial,300).ok(),39);
    auto release=H::prepare(m,initial,6,A::release,nullptr,300);CHECK(release.ok(),40);
    CHECK(exercise(*release.get(),illegal,illegal),41);
    CHECK(!H::prepare(m,initial,7,A::undo,nullptr,300).ok(),42);
    CHECK(!H::prepare(m,initial,7,A::release,nullptr,300).ok(),43);
    CHECK(!H::prepare(m,initial,7,static_cast<A>(255),nullptr,300).ok(),44);
    CHECK(!H::prepare(m,initial,7,A::save,nullptr,300).ok(),45);
    auto floor=H::recover(m,initial,300);CHECK(floor.ok(),46);
    H::Medium fresh{};CHECK(execute(fresh,*init.get(),initial,data_writes+selector_writes)==ok,47);
    CHECK(H::recover(fresh,floor.get()->floor,300).status()==Status::conflict,48);
    auto original=old;CHECK(Cat::restore(old,illegal,300)==Status::conflict && old==original,49);
    auto bad=original;bad[0]=0;CHECK(Cat::restore(old,bad,300)==Status::invalid && old==original,50);
    // Recomputed CRC is not authority. Validate structural selector lineage,
    // selection transitions and active/retained catalog cross-checks.
    auto rewrite=[&](H::Medium& medium,std::uint8_t slot,std::size_t index,std::uint8_t value) noexcept {
        auto& raw=medium.selectors[slot];auto meta=H::Selector::inspect(raw,true);
        if (!meta.ok()) return false;
        std::array<std::uint8_t,32> payload{};
        for (std::size_t i=0;i<payload.size();++i) payload[i]=raw[H::Selector::payload_offset+i];
        payload[index]=value;
        if (H::Selector::encode(raw,meta.get()->generation,1,payload)!=ok) return false;
        raw[H::Selector::marker_offset]=H::Selector::committed;return true;
    };
    const auto latest=floor.get()->selector;
    corrupt=m;CHECK(rewrite(corrupt,latest,30,1) && !H::recover(corrupt,initial,300).ok(),51);
    corrupt=m;CHECK(rewrite(corrupt,latest,28,3) && !H::recover(corrupt,initial,300).ok(),52);
    corrupt=m;CHECK(rewrite(corrupt,latest,0,78) && !H::recover(corrupt,initial,300).ok(),53);
    corrupt=m;CHECK(rewrite(corrupt,latest,24,5) && !H::recover(corrupt,initial,300).ok(),54);
    corrupt=m;const auto other_slot=static_cast<std::uint8_t>((floor.get()->active+1U)%3U);
    corrupt.data[other_slot]=corrupt.data[floor.get()->active];
    CHECK(rewrite(corrupt,latest,28,other_slot) && !H::recover(corrupt,initial,300).ok(),55);
    // A complete new selector can survive a lost ACK; old floor may discover
    // forward only. A later supplied floor rejects the earlier whole medium.
    auto late=H::prepare(m,initial,7,A::pin,nullptr,300);CHECK(late.ok(),56);
    auto ack_lost=m;CHECK(execute(ack_lost,*late.get(),initial,selector_writes)==ok,57);
    auto forward=H::recover(ack_lost,floor.get()->floor,300);
    CHECK(forward.ok() && forward.get()->floor.sequence==8 && forward.get()->retained==forward.get()->active,58);
    CHECK(!H::recover(m,forward.get()->floor,300).ok(),59);
    corrupt=m;corrupt.selectors[1U-latest]={};
    CHECK(rewrite(corrupt,latest,24,5) && !H::recover(corrupt,initial,300).ok(),60);
    corrupt=m;auto& raw=corrupt.data[floor.get()->active];
    std::array<std::uint8_t,8+Cat::byte_size> foreign{};
    for (std::size_t i=0;i<foreign.size();++i) foreign[i]=raw[H::Data::payload_offset+i];
    foreign[0]=78;CHECK(H::Data::encode(raw,floor.get()->floor.generation,1,foreign)==ok,61);
    raw[H::Data::marker_offset]=H::Data::committed;
    CHECK(!H::recover(corrupt,initial,300).ok(),62);
    // Terminal selector and generation values must never wrap.
    corrupt=m;corrupt.selectors[1U-latest]={};
    std::array<std::uint8_t,32> terminal{};
    for (std::size_t i=0;i<terminal.size();++i) terminal[i]=m.selectors[latest][H::Selector::payload_offset+i];
    CHECK(H::Selector::encode(corrupt.selectors[latest],UINT64_MAX,1,terminal)==ok,63);
    corrupt.selectors[latest][H::Selector::marker_offset]=H::Selector::committed;
    CHECK(H::recover(corrupt,initial,300).ok() && H::prepare(corrupt,initial,UINT64_MAX,A::pin,nullptr,300).status()==Status::resource_limit,64);
    corrupt=m;corrupt.selectors[1U-latest]={};
    for (std::size_t i=8;i<16;++i) terminal[i]=255;
    CHECK(H::Selector::encode(corrupt.selectors[latest],7,1,terminal)==ok,65);
    corrupt.selectors[latest][H::Selector::marker_offset]=H::Selector::committed;
    foreign[0]=77;auto& last_data=corrupt.data[floor.get()->active];
    CHECK(H::Data::encode(last_data,UINT64_MAX,1,foreign)==ok,66);
    last_data[H::Data::marker_offset]=H::Data::committed;
    CHECK(H::recover(corrupt,initial,300).ok() && H::prepare(corrupt,initial,7,A::save,&illegal,300).status()==Status::resource_limit,67);
    std::printf("preset history: 67 assertion groups, %u transaction cuts + %zu initialization cuts; medium=%zu plan=%zu floor=%zu B\n",cuts,data_writes+selector_writes,sizeof(H::Medium),sizeof(H::Plan),sizeof(H::Floor));
}
