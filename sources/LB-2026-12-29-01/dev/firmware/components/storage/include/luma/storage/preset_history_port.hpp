#pragma once

#include "luma/storage/history_floor.hpp"

namespace luma::storage {

// PresetStore port; one serialized, non-reentrant backend claim covers BOTH
// media. Backend methods are bounded/noexcept and must hold maintenance and
// resource proof for any write, including recovery floor advancement.
// snapshot reads both media; write_data/selector commit marker last with staged
// readback; advance_floor compares and commits independent trusted journal.
// Scratch is caller-owned, shared only by serialized callers on one task.
// Backend reserve_scratch/release_scratch must account for its full size and
// hold the resource proof until release; no actual native allocator is implied.
// Backend errors may be ambiguous. No raw plan is accepted from a caller.
// This portable composition does not qualify native flash or authenticate it.
template<std::size_t Slots,class Backend>
class PresetHistoryPort final {
    using H=PresetHistory<Slots>;
    using F=HistoryFloor<Slots>;
    using Status=contracts::Status;
    using Floor=typename H::Floor;
    using State=typename H::State;
    using Medium=typename H::Medium;
    using Catalog=typename H::Catalog;
    using Action=typename H::Action;
    using Data=typename H::Data;
    using Selector=typename H::Selector;
    using Plan=typename H::Plan;
public:
    using CommittedState=State;
    class Scratch final {
        friend class PresetHistoryPort;
        Medium medium_{};
        const void* owner_{};
    public:
        Scratch() noexcept = default;
        Scratch(const Scratch&)=delete;
        Scratch& operator=(const Scratch&)=delete;
    };
    PresetHistoryPort(Backend& backend,Scratch& scratch,std::uint64_t lineage,std::uint32_t capacity) noexcept
        : backend_(backend),scratch_(scratch),lineage_(lineage),capacity_(capacity) {}
    PresetHistoryPort(const PresetHistoryPort&)=delete;
    PresetHistoryPort& operator=(const PresetHistoryPort&)=delete;
    [[nodiscard]] bool claim(const void* who) noexcept {
        if (!who || owner_ || !lineage_ || !capacity_ || !backend_.claim(this)) return false;
        owner_=who;observed_.reset();return true;
    }
    void release(const void* who) noexcept {
        if (who!=owner_ || !owner_) return;
        observed_.reset();owner_=nullptr;backend_.release(this);
    }
    [[nodiscard]] Status read(const void* who,Catalog& out,std::uint64_t& generation) noexcept {
        if (!owner_ || who!=owner_) return Status::unauthorized;
        observed_.reset();
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State s{};
        if (auto st=load(medium,s);st!=Status::ok) return st;
        auto b=catalog(medium,s.active);
        for (std::size_t i=0;i<out.size();++i) out[i]=b[i];
        generation=s.floor.generation;observed_=s;return Status::ok;
    }
    [[nodiscard]] Status commit(const void* who,std::uint64_t expected,const Catalog& next) noexcept {
        if (!owner_ || who!=owner_) return Status::unauthorized;
        if (!observed_ || observed_->floor.generation!=expected) return Status::conflict;
        const auto prior=*observed_;observed_.reset();
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto st=load(medium,live);st!=Status::ok) return st;
        if (!same(prior,live)) return Status::conflict;
        auto p=H::prepare(medium,live.floor,live.floor.sequence,Action::save,&next,capacity_);
        if (!p.ok()) return p.status();
        return execute(medium,live,*p.get(),Action::save);
    }
    [[nodiscard]] Status matches(const void* who,std::uint64_t expected,const Catalog& next) noexcept {
        if (!owner_ || who!=owner_) return Status::unauthorized;
        observed_.reset();
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto s=load(medium,live);s!=Status::ok) return s;
        if (live.floor.generation!=expected) return Status::conflict;
        const auto actual=catalog(medium,live.active);
        for (std::size_t i=0;i<next.size();++i) if (actual[i]!=next[i]) return Status::conflict;
        observed_=live;return Status::ok;
    }
    // Read-only owner observation: unlike read(), never advances a pending
    // floor. Output is written only after exact committed selector/floor match.
    // This does not establish trust in bytes or authorize a mount by itself.
    [[nodiscard]] Status observe_committed(const void* who,State& out,Catalog& bytes) noexcept {
        if (!owner_ || who!=owner_) return Status::unauthorized;
        observed_.reset();
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto s=committed_state(medium,live);s!=Status::ok) return s;
        const auto selected=catalog(medium,live.active);
        for (std::size_t k=0;k<bytes.size();++k) bytes[k]=selected[k];
        out=live;return Status::ok;
    }
    // Exact read-only revalidation after a fresh mount policy. Sequence,
    // generation, retained state, selector identity and bytes must all match.
    [[nodiscard]] Status matches_committed(const void* who,const State& expected,const Catalog& bytes) noexcept {
        if (!owner_ || who!=owner_) return Status::unauthorized;
        observed_.reset();
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto s=committed_state(medium,live);s!=Status::ok) return s;
        return same(expected,live) && exact_catalog(medium,live.active,bytes)?Status::ok:Status::conflict;
    }
    // Verify ONE exact retained selector transition by replaying the actual
    // history planner. Both endpoint catalogs must come from independent
    // trusted identity proof under this claim; the floor alone authenticates
    // neither bytes nor authorization. Caller must prove retention/undo policy
    // separately. Older overwritten history is deliberately not inferred.
    // No floor repair, media write, or cached commit/mount permission.
    [[nodiscard]] Status verify_committed_successor(const void* who,Floor origin,const Catalog& prior,
            Floor current,const Catalog& next,Action action) noexcept {
        if (!owner_ || who!=owner_) return Status::unauthorized;
        observed_.reset();
        if (!F::advances(origin,current)) return Status::conflict;
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto s=committed_state(medium,live);s!=Status::ok) return s;
        if (!F::equal(live.floor,current) || !exact_catalog(medium,live.active,next)) return Status::conflict;
        // Mask only the scratch copy to recover the exact predecessor. The
        // writer's retained selector is never modified on the actual medium.
        auto& marker=medium.selectors[live.selector][Selector::marker_offset];
        marker=0;
        auto previous=H::recover(medium,origin,capacity_);
        if (!previous.ok() || !F::equal(previous.get()->floor,origin) ||
            !exact_catalog(medium,previous.get()->active,prior)) {
            marker=Selector::committed;return Status::conflict;
        }
        auto plan=H::prepare(medium,origin,origin.sequence,action,action==Action::save?&next:nullptr,capacity_);
        marker=Selector::committed;
        if (!plan.ok()) return plan.status();
        const auto& p=*plan.get();
        if (p.selector_slot!=live.selector || !exact_committed<Selector>(medium.selectors[live.selector],p.selector))
            return Status::conflict;
        if (p.data_slot!=H::none && (p.data_slot!=live.active ||
            !exact_committed<Data>(medium.data[live.active],p.data))) return Status::conflict;
        return Status::ok;
    }
    // Read exact committed state or its adjacent predecessor. The inspector
    // receives raw selector and retained data bytes under the scratch lease;
    // views are synchronous and must not escape. No repair or cached grant.
    template<class Inspect>
    [[nodiscard]] Status observe_checkpoint(const void* who,Floor current,const Floor* origin,
            State& out,Catalog& bytes,Inspect&& inspect) noexcept {
        static_assert(noexcept(inspect(std::span<const std::uint8_t>{},std::span<const std::uint8_t>{})));
        if (!owner_ || who!=owner_) return Status::unauthorized;
        observed_.reset();
        if (origin && !F::advances(*origin,current)) return Status::conflict;
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto s=committed_state(medium,live);s!=Status::ok) return s;
        if (!F::equal(live.floor,current)) return Status::conflict;
        if (origin) {
            auto& marker=medium.selectors[live.selector][Selector::marker_offset];
            marker=0;auto previous=H::recover(medium,*origin,capacity_);marker=Selector::committed;
            if (!previous.ok() || !F::equal(previous.get()->floor,*origin)) return Status::conflict;
            live=*previous.get();
        }
        const auto retained=live.retained==H::none?std::span<const std::uint8_t>{}:
            std::span<const std::uint8_t>(medium.data[live.retained]);
        if (auto s=inspect(std::span<const std::uint8_t>(medium.selectors[live.selector]),retained);s!=Status::ok) return s;
        const auto selected=catalog(medium,live.active);
        for (std::size_t k=0;k<bytes.size();++k) bytes[k]=selected[k];
        out=live;return Status::ok;
    }
    // Retention/undo require a detached store and explicit trusted policy. A
    // subsequent Store must use a new runtime epoch. No optimistic publication.
    template<class Permit>
    [[nodiscard]] Status maintain(Floor expected,Action action,Permit&& permit) noexcept {
        static_assert(noexcept(permit(action)));
        if (owner_) return Status::busy;
        if (action!=Action::pin && action!=Action::release && action!=Action::undo) return Status::invalid;
        if (auto s=permit(action);s!=Status::ok) return s;
        if (!claim(this)) return Status::busy;
        struct Release {PresetHistoryPort& port;~Release(){port.release(&port);}} guard{*this};
        ScratchLease lease(*this);if (lease.status!=Status::ok) return lease.status;
        auto& medium=scratch_.medium_;State live{};
        if (auto s=load(medium,live);s!=Status::ok) return s;
        if (!F::equal(expected,live.floor)) return Status::conflict;
        auto p=H::prepare(medium,live.floor,live.floor.sequence,action,nullptr,capacity_);
        if (!p.ok()) return p.status();
        if (auto s=permit(action);s!=Status::ok) return s;
        return execute(medium,live,*p.get(),action);
    }
private:
    struct ScratchLease final {
        PresetHistoryPort& port;
        Status status{Status::busy};
        explicit ScratchLease(PresetHistoryPort& p) noexcept : port(p) {
            static_assert(noexcept(p.backend_.reserve_scratch(&p,sizeof(Scratch))) &&
                          noexcept(p.backend_.release_scratch(&p)));
            if (p.scratch_.owner_) return;
            p.scratch_.owner_=&p;
            status=p.backend_.reserve_scratch(&p,sizeof(Scratch));
            if (status!=Status::ok) p.scratch_.owner_=nullptr;
        }
        ~ScratchLease() {
            if (status!=Status::ok) return;
            port.backend_.release_scratch(&port);
            port.scratch_.owner_=nullptr;
        }
        ScratchLease(const ScratchLease&)=delete;
        ScratchLease& operator=(const ScratchLease&)=delete;
    };
    // Compare all bytes including the committed marker without copying the
    // staged record into another stack buffer. Encoding is unchanged.
    template<class R>
    static bool exact_committed(const typename R::Bytes& actual,const typename R::Bytes& staged) noexcept {
        if (actual[R::marker_offset]!=R::committed) return false;
        for (std::size_t i=0;i<actual.size();++i)
            if (i!=R::marker_offset && actual[i]!=staged[i]) return false;
        return true;
    }
    static bool same(const State& a,const State& b) noexcept {
        return F::equal(a.floor,b.floor) && a.active==b.active && a.retained==b.retained &&
            a.retained_generation==b.retained_generation && a.selector==b.selector;
    }
    static auto catalog(const Medium& m,std::uint8_t slot) noexcept {
        return std::span<const std::uint8_t>(m.data[slot]).subspan(Data::payload_offset+8,Catalog{}.size());
    }
    [[nodiscard]] Status snapshot(Medium& m,Floor& floor) noexcept {
        if (auto s=backend_.snapshot(this,m,floor);s!=Status::ok) return s;
        return floor.lineage==lineage_?Status::ok:Status::conflict;
    }
    static bool exact_catalog(const Medium& m,std::uint8_t slot,const Catalog& expected) noexcept {
        const auto bytes=catalog(m,slot);
        for (std::size_t k=0;k<expected.size();++k) if (bytes[k]!=expected[k]) return false;
        return true;
    }
    [[nodiscard]] Status committed_state(Medium& m,State& state) noexcept {
        // Never inherit a previous snapshot if a faulty backend reports a
        // successful short/no-op read. Full fresh snapshot remains mandatory.
        for (auto& record:m.data) record.fill(0);
        for (auto& record:m.selectors) record.fill(0);
        Floor floor{};if (auto s=snapshot(m,floor);s!=Status::ok) return s;
        auto r=H::recover(m,floor,capacity_);if (!r.ok()) return r.status();
        if (!F::equal(floor,r.get()->floor)) return Status::conflict;
        state=*r.get();return Status::ok;
    }
    [[nodiscard]] Status load(Medium& m,State& state) noexcept {
        // Fresh ordinary recovery must not inherit a successful stale read.
        for(auto& raw:m.data) raw.fill(0);
        for(auto& raw:m.selectors) raw.fill(0);
        Floor floor{};if (auto s=snapshot(m,floor);s!=Status::ok) return s;
        auto r=H::recover(m,floor,capacity_);if (!r.ok()) return r.status();
        state=*r.get();
        if (F::equal(floor,state.floor)) return Status::ok;
        // Only one unacknowledged selector transition can be outstanding.
        if (!F::advances(floor,state.floor)) return Status::conflict;
        auto& marker=m.selectors[state.selector][Selector::marker_offset];
        marker=0;auto predecessor=H::recover(m,floor,capacity_);marker=Selector::committed;
        if (!predecessor.ok() || !F::equal(predecessor.get()->floor,floor)) return Status::conflict;
        return persist_floor(m,floor,state);
    }
    [[nodiscard]] Status persist_floor(Medium& m,Floor expected,const State& next) noexcept {
        if (auto s=backend_.advance_floor(this,expected,next.floor);s!=Status::ok) return s;
        Floor actual{};if (auto s=snapshot(m,actual);s!=Status::ok) return s;
        if (!F::equal(actual,next.floor)) return Status::conflict;
        auto r=H::recover(m,actual,capacity_);
        return r.ok() && same(*r.get(),next)?Status::ok:Status::conflict;
    }
    [[nodiscard]] Status execute(Medium& m,const State& before,const Plan& p,Action action) noexcept {
        // Plan is generated privately from the claimed live snapshot. Never
        // recycle the selected/protected slot. Readback compares full bytes.
        if (p.selector_slot==before.selector || p.data_slot==before.active ||
            (p.data_slot!=H::none && p.data_slot==before.retained)) return Status::conflict;
        // Opt-in evidence gate, before recycling any predecessor data or
        // selector. The backend must keep this claim and authority stable
        // across the actual mutators. Legacy host ports are unchanged.
        if constexpr (requires { backend_.authorize_history_edit(this,before.floor,std::span<const std::uint8_t>{},
                std::span<const std::uint8_t>{},std::span<const std::uint8_t>{},action); }) {
            const auto retained=before.retained==H::none?std::span<const std::uint8_t>{}:
                std::span<const std::uint8_t>(m.data[before.retained]);
            const auto selector=std::span<const std::uint8_t>(m.selectors[before.selector]);
            static_assert(noexcept(backend_.authorize_history_edit(this,before.floor,catalog(m,before.active),selector,retained,action)));
            if (auto s=backend_.authorize_history_edit(this,before.floor,catalog(m,before.active),selector,retained,action);s!=Status::ok) return s;
        }
        if (p.data_slot!=H::none) {
            if (auto s=backend_.write_data(this,p.data_slot,p.data);s!=Status::ok) return s;
            Floor f{};if (auto s=snapshot(m,f);s!=Status::ok) return s;
            if (!exact_committed<Data>(m.data[p.data_slot],p.data) || !F::equal(f,before.floor)) return Status::conflict;
            auto old=H::recover(m,f,capacity_);
            if (!old.ok() || !same(*old.get(),before)) return Status::conflict;
        }
        if (auto s=backend_.write_selector(this,p.selector_slot,p.selector);s!=Status::ok) return s;
        Floor f{};if (auto s=snapshot(m,f);s!=Status::ok) return s;
        if (!exact_committed<Selector>(m.selectors[p.selector_slot],p.selector) || !F::equal(f,before.floor)) return Status::conflict;
        auto next=H::recover(m,f,capacity_);
        if (!next.ok() || next.get()->selector!=p.selector_slot || !F::advances(f,next.get()->floor)) return Status::conflict;
        if (p.data_slot!=H::none) {
            if (next.get()->active!=p.data_slot || !exact_committed<Data>(m.data[p.data_slot],p.data)) return Status::conflict;
        }
        if (auto s=persist_floor(m,f,*next.get());s!=Status::ok) return s;
        // Verify exact selected bytes again after independent floor ACK.
        if (!exact_committed<Selector>(m.selectors[p.selector_slot],p.selector)) return Status::conflict;
        if (p.data_slot!=H::none && !exact_committed<Data>(m.data[p.data_slot],p.data)) return Status::conflict;
        observed_=*next.get();return Status::ok;
    }
    Backend& backend_;
    Scratch& scratch_;
    const std::uint64_t lineage_;
    const std::uint32_t capacity_;
    const void* owner_{};
    std::optional<State> observed_;
};

} // namespace luma::storage
