#pragma once

#include "scoped_request_admission.hpp"
#include "luma/storage/preset_store.hpp"
#include <string_view>

namespace luma::app {

enum class CatalogAction : std::uint8_t { select, create, replace, erase, manual, observe };
// Peer is supplied by a trusted authenticated adapter, not decoded from data.
// Runtime and storage epochs/revisions are independent freshness domains.
struct CatalogRequest {
    CommandPeer peer;
    std::uint64_t runtime_epoch{}, expires_us{};
    storage::CatalogStamp catalog;
    std::uint32_t preset_id{};
};

// Stable wire option: Manual (0), or preset- followed by decimal ID with
// at least four digits. Owned bounded bytes; no mutable labels or truncation.
struct PresetOptionToken {
    std::array<char,17> bytes{};
    std::uint8_t size{};
    [[nodiscard]] std::string_view view() const noexcept {return size<=bytes.size()?std::string_view{bytes.data(),size}:std::string_view{};}
    [[nodiscard]] static auto encode(std::uint32_t id) noexcept;
    [[nodiscard]] static contracts::Result<std::uint32_t> decode(std::string_view token) noexcept;
};
inline auto PresetOptionToken::encode(std::uint32_t id) noexcept {
        using R=contracts::Result<PresetOptionToken>;
        if (id==UINT32_MAX) return R::failure(contracts::Status::invalid);
        PresetOptionToken out{};
        if (!id) {
            constexpr std::string_view manual="Manual";
            for (std::size_t i=0;i<manual.size();++i) out.bytes[i]=manual[i];
            out.size=6;return R::success(std::move(out));
        }
        constexpr std::string_view prefix="preset-";
        for (std::size_t i=0;i<prefix.size();++i) out.bytes[i]=prefix[i];
        std::array<char,10> digits{};std::size_t n=0;
        do {digits[n++]=static_cast<char>('0'+id%10U);id/=10U;} while (id || n<4);
        for (std::size_t i=0;i<n;++i) out.bytes[prefix.size()+i]=digits[n-1-i];
        out.size=static_cast<std::uint8_t>(prefix.size()+n);return R::success(std::move(out));
    }
inline contracts::Result<std::uint32_t> PresetOptionToken::decode(std::string_view token) noexcept {
        using R=contracts::Result<std::uint32_t>;
        using contracts::Status;
        if (token=="Manual") return R::success(0U);
        if (token.size()<11 || token.size()>17 || !token.starts_with("preset-")) return R::failure(Status::invalid);
        std::uint64_t id=0;
        for (auto c:token.substr(7)) {
            if (c<'0' || c>'9') return R::failure(Status::invalid);
            id=id*10U+static_cast<unsigned>(c-'0');
        }
        if (!id || id>=UINT32_MAX) return R::failure(Status::invalid);
        auto canonical=encode(static_cast<std::uint32_t>(id));
        if (!canonical.ok() || canonical.get()->view()!=token) return R::failure(Status::invalid);
        return R::success(static_cast<std::uint32_t>(id));
    }

// App-private cold-path composition, single owner task, no retained endpoint.
// Gate/Store/Root outlive calls; no callback may reenter selection or mutation.
// ReferenceSlots is explicit admitted metadata capacity; zero preserves legacy
// behavior and cannot issue tagged witnesses. Gate clock and runtime command
// clock must share the same monotonic domain.
// Gate: monotonic now_us(), live epoch(), permits(request, action), and
// write_ready(request) (maintenance + resource proof for the entire write).
// All are bounded/noexcept. Gate is a trusted policy, not TLS/identity proof.
// Native storage port must independently hold the maintenance proof through
// actual commit. A synchronous committed write cannot be undone by revocation.
// No optimistic selected-preset state; select returns admission receipt only.
template<class Store,class Gate,std::size_t ReferenceSlots=0>
class PresetCatalogAccess final {
    using Status=contracts::Status;
    using Receipt=contracts::Result<storage::CatalogReceipt>;
public:
    PresetCatalogAccess(Store& store,Gate& gate,std::uint64_t max_ttl) noexcept
        : store_(store),gate_(gate),max_ttl_(max_ttl) {}
    PresetCatalogAccess(const PresetCatalogAccess&)=delete;
    PresetCatalogAccess& operator=(const PresetCatalogAccess&)=delete;

    // Same monotonic domain as transport admission; owner-task observations only.
    [[nodiscard]] bool clock_faulted() const noexcept {return clock_fault_;}
    [[nodiscard]] std::uint64_t clock_high_water() const noexcept {return last_;}
    // Trusted serialized owner passes an already observed sample in the
    // same clock domain; never lower the floor or clear a sticky fault.
    void advance_clock_floor(std::uint64_t observed) noexcept {if (observed>last_) last_=observed;}

    struct NoAdditionalSelectGate {
        Status operator()() const noexcept {return Status::ok;}
    };

    // Explicit selection resolves an owned immutable scene, then invokes the
    // existing common endpoint. Catalog auth is rechecked after cold IO.
    // The normal gateway owns light auth, revision, TTL, dedup and OFF fences.
    template<class Root,class FinalGate=NoAdditionalSelectGate>
    [[nodiscard]] AdmissionReceipt select(Root& root,CatalogRequest request,
            std::optional<std::uint64_t> light_revision,std::uint64_t request_id,FinalGate final_gate={}) noexcept {
        static_assert(noexcept(final_gate()));
        if (auto s=check(request,CatalogAction::select);s!=Status::ok) return {s};
        const bool native=is_native(request.peer.transport);
        if (native!=static_cast<bool>(request_id) || (native && !light_revision)) return {Status::invalid};
        const auto endpoint=root.endpoint(request.peer);
        if (!endpoint) return {Status::conflict};
        {
            const auto live=root.intent();
            if (!live || live->stamp.epoch!=request.runtime_epoch) return {Status::conflict};
        }
        auto bytes=store_.resolve(request.catalog,request.preset_id);
        if (!bytes.ok()) return {bytes.status()};
        if (auto s=check(request,CatalogAction::select);s!=Status::ok) return {s};
        // The bound endpoint rechecks the runtime epoch at submission. Do
        // not preempt the gateway's historical native replay with a stale
        // light-revision check, or retain a second intent snapshot.
        if constexpr (ReferenceSlots==0) {
            if (auto s=final_gate();s!=Status::ok) return {s};
            return endpoint->submit_preset(*bytes.get(),request.expires_us,light_revision,request_id);
        } else {
            // Explicit tagged path: no fallback to untagged submit_preset.
            // The witness is provenance, not permission. Synchronous submit
            // may query permits_preset but cannot reenter selection or edits.
            auto scene=contracts::ScenePresetCodec::decode(*bytes.get(),UINT32_MAX);
            if (!scene.ok()) return {scene.status()};
            const auto current=store_.stamp();
            if (!current.ok()) return {current.status()};
            if (*current.get()!=request.catalog) return {Status::conflict};
            const OwnerCommand command{request.peer,CommandOperation::light,request.runtime_epoch,request.expires_us,
                light_revision,scene.get()->patch(),{request.catalog.epoch,request.catalog.generation,request.preset_id}};
            if (auto s=final_gate();s!=Status::ok) return {s};
            return submit_reference(*endpoint,command,request_id);
        }
    }

    // Explicit Manual is a typed association command, not a zero-ID preset
    // lookup or a synthesized light patch. Same queue/replay/witness budget.
    template<class Root,class FinalGate=NoAdditionalSelectGate>
    [[nodiscard]] AdmissionReceipt select_manual(Root& root,CatalogRequest request,
            std::optional<std::uint64_t> light_revision,std::uint64_t request_id,FinalGate final_gate={}) noexcept {
        static_assert(noexcept(final_gate()));
        if constexpr (ReferenceSlots==0) return {Status::unsupported};
        if (auto s=check(request,CatalogAction::manual);s!=Status::ok) return {s};
        const bool native=is_native(request.peer.transport);
        if ((request_id!=0)!=native || (native && !light_revision)) return {Status::invalid};
        const auto endpoint=root.endpoint(request.peer);
        if (!endpoint) return {Status::conflict};
        const auto current=store_.stamp();
        if (!current.ok()) return {current.status()};
        if (*current.get()!=request.catalog) return {Status::conflict};
        const OwnerCommand command{request.peer,CommandOperation::preset_manual,request.runtime_epoch,request.expires_us,
            light_revision,{}, {request.catalog.epoch,request.catalog.generation,0}};
        if (auto s=final_gate();s!=Status::ok) return {s};
        return submit_reference(*endpoint,command,request_id);
    }

    // Standard HA/MQTT absolute set; no invented request ID or exactly-once
    // guarantee. Caller owns broker admission, retained/reconnect fence, TTL.
    template<class Root>
    [[nodiscard]] AdmissionReceipt select_option(Root& root,CatalogRequest request,std::string_view token) noexcept {
        if constexpr (ReferenceSlots==0) return {Status::unsupported};
        if (request.preset_id || (request.peer.transport!=ControlTransport::home_assistant &&
            request.peer.transport!=ControlTransport::mqtt)) return {Status::invalid};
        auto id=PresetOptionToken::decode(token);if (!id.ok()) return {id.status()};
        request.preset_id=*id.get();
        return request.preset_id?select(root,request,{},0):select_manual(root,request,{},0);
    }

    // Transport-facing checked absolute selection. The arrival stamp is
    // trusted owner metadata, not wire data. Check after cold resolution and
    // the final live transport callback, including OFF without revision change.
    // Retain the observed revision in the typed command for queued dispatch.
    template<class Root,class Authorize>
    [[nodiscard]] AdmissionReceipt select_option_checked(Root& root,CatalogRequest request,std::string_view token,
            contracts::ControlStamp expected,Authorize authorize) noexcept {
        static_assert(noexcept(authorize()));
        if constexpr (ReferenceSlots==0) return {Status::unsupported};
        else {
            if (request.preset_id || (request.peer.transport!=ControlTransport::home_assistant &&
                request.peer.transport!=ControlTransport::mqtt)) return {Status::invalid};
            if (!expected.epoch || expected.epoch!=request.runtime_epoch) return {Status::conflict};
            auto id=PresetOptionToken::decode(token);if (!id.ok()) return {id.status()};
            request.preset_id=*id.get();
            const auto fresh=[&]() noexcept {
                const auto live=root.intent();
                return live?contracts::check_expectation(live->stamp,{expected.epoch,expected.off_fence,expected.revision}):Status::conflict;
            };
            if (auto s=fresh();s!=Status::ok) return {s};
            const auto final_gate=[&]() noexcept {
                if (auto s=authorize();s!=Status::ok) return s;
                const auto current=store_.stamp();
                if (!current.ok()) return current.status();
                if (*current.get()!=request.catalog) return Status::conflict;
                return fresh();
            };
            return request.preset_id?select(root,request,expected.revision,0,final_gate):
                select_manual(root,request,expected.revision,0,final_gate);
        }
    }

    // Owner-task in-memory revalidation for admission/dispatch and future
    // scene publication. An exact witness does not authorize a command: live
    // policy, runtime epoch, deadline and ready catalog stamp are mandatory.
    // Store's exclusive owner and generation contract prohibit same-stamp
    // catalog mutation; this is not native storage authentication.
    [[nodiscard]] bool permits_preset(const OwnerCommand& command) noexcept {
        if (command.preset.empty() || !valid_preset_reference(command)) return false;
        for (const auto& record:references_) {
            if (!same_reference(record,command)) continue;
            const CatalogRequest request{command.peer,command.epoch,command.expires_us,
                {command.preset.catalog_epoch,command.preset.generation},command.preset.id};
            if (check(request,command.operation==CommandOperation::preset_manual?CatalogAction::manual:CatalogAction::select)!=Status::ok) return false;
            const auto current=store_.stamp();
            return current.ok() && *current.get()==request.catalog;
        }
        return false;
    }

    // Cold owner-task reporting, separate from request authorization/expiry.
    // Never publish a historical ID if the catalog is not ready or its
    // generation has changed. The caller still owns read/transport authority.
    template<class Scene>
    [[nodiscard]] PresetReference reported_selection(const Scene& scene) const noexcept {
        static_assert(noexcept(scene.reported_selection(std::uint64_t{},std::uint64_t{})));
        const auto current=store_.stamp();
        return current.ok()?scene.reported_selection(current.get()->epoch,current.get()->generation):PresetReference{};
    }

    // One owned option/state pair from the same ready catalog and committed
    // owner. Manual is always option zero; no ID inferred from preferences.
    // A failed read/policy/root check yields no snapshot, not fake Manual.
    // Actual MQTT outbox must separately fence captured values on publish.
    struct SelectionSnapshot {
        storage::CatalogStamp catalog;
        std::uint64_t runtime_epoch{};
        typename Store::IdList options;
        std::uint32_t selected{};
        [[nodiscard]] std::size_t option_count() const noexcept {return std::size_t{options.count}+1;}
        [[nodiscard]] contracts::Result<PresetOptionToken> option(std::size_t i) const noexcept {
            if (i>=option_count() || i>options.ids.size()) return contracts::Result<PresetOptionToken>::failure(Status::invalid);
            return PresetOptionToken::encode(i?options.ids[i-1]:0);
        }
        [[nodiscard]] auto state() const noexcept {return PresetOptionToken::encode(selected);}
    };
    template<class Root>
    [[nodiscard]] auto snapshot_selection(const Root& root,CatalogRequest request) noexcept {
        using R=contracts::Result<SelectionSnapshot>;
        if constexpr (ReferenceSlots==0) return R::failure(Status::unsupported);
        if (auto s=check(request,CatalogAction::observe);s!=Status::ok) return R::failure(s);
        if (!root.selection_report_ready(request.runtime_epoch)) return R::failure(Status::conflict);
        auto ids=store_.list_ids(request.catalog);if (!ids.ok()) return R::failure(ids.status());
        if (auto s=check(request,CatalogAction::observe);s!=Status::ok) return R::failure(s);
        const auto current=store_.stamp();
        if (!current.ok()) return R::failure(current.status());
        if (*current.get()!=request.catalog || !root.selection_report_ready(request.runtime_epoch)) return R::failure(Status::conflict);
        const auto selected=root.reported_selection(request.catalog.epoch,request.catalog.generation);
        if (!root.selection_report_ready(request.runtime_epoch)) return R::failure(Status::conflict);
        if (!selected.empty()) {
            if (selected.catalog_epoch!=request.catalog.epoch || selected.generation!=request.catalog.generation || !selected.id)
                return R::failure(Status::conflict);
            bool found=false;
            for (std::size_t i=0;i<ids.get()->count;++i) if (ids.get()->ids[i]==selected.id) found=true;
            if (!found) return R::failure(Status::conflict);
        }
        return R::success(SelectionSnapshot{request.catalog,request.runtime_epoch,*ids.get(),selected.id});
    }

    // Explicit cold owner reconciliation, not an admitted command, selection
    // by content, or implicit refresh during reporting. No new witness. The
    // request authorizes reading the same historical ID at a fresh stamp.
    // Keep the owner/gate/store serialized and do not reenter from policy.
    struct NoAdditionalReconcileGate {
        Status operator()(const CatalogRequest&,const contracts::LightPatch&) const noexcept {return Status::ok;}
    };
    template<class Scene,class GateCheck=NoAdditionalReconcileGate>
    [[nodiscard]] Status reconcile_selection(Scene& scene,CatalogRequest request,GateCheck final_gate={}) noexcept {
        if constexpr (ReferenceSlots==0) return Status::unsupported;
        if (auto admitted=check(request,CatalogAction::select);admitted!=Status::ok) return admitted;
        const auto previous=scene.last_committed_selection();
        if (!previous || previous->preset.empty() || previous->scene.request_stamp.epoch!=request.runtime_epoch ||
            previous->preset.catalog_epoch!=request.catalog.epoch || previous->preset.id!=request.preset_id ||
            request.catalog.generation<=previous->preset.generation) return Status::conflict;
        auto bytes=store_.resolve(request.catalog,request.preset_id);
        if (!bytes.ok()) return bytes.status();
        if (auto authorized=check(request,CatalogAction::select);authorized!=Status::ok) return authorized;
        auto resolved=contracts::ScenePresetCodec::decode(*bytes.get(),UINT32_MAX);
        if (!resolved.ok()) return resolved.status();
        const auto permit=[&]() noexcept {
            if (auto authorized=check(request,CatalogAction::select);authorized!=Status::ok) return authorized;
            static_assert(noexcept(final_gate(request,resolved.get()->patch())));
            if (auto s=final_gate(request,resolved.get()->patch());s!=Status::ok) return s;
            const auto current=store_.stamp();
            if (!current.ok()) return current.status();
            return *current.get()==request.catalog?Status::ok:Status::conflict;
        };
        return scene.reconcile_preset_reference(*previous,
            {request.catalog.epoch,request.catalog.generation,request.preset_id},resolved.get()->patch(),permit);
    }

    // Only native management transports are admitted by this candidate.
    // These methods do not create a separate request-ID replay namespace:
    // exact catalog generation is the compare-and-commit token.
    [[nodiscard]] Receipt create(CatalogRequest request,std::span<const std::uint8_t> scene) noexcept {
        if (auto s=check(request,CatalogAction::create);s!=Status::ok) return Receipt::failure(s);
        return store_.create_checked(request.catalog,scene,[&]() noexcept {return check(request,CatalogAction::create);});
    }
    [[nodiscard]] Receipt replace(CatalogRequest request,std::span<const std::uint8_t> scene) noexcept {
        if (auto s=check(request,CatalogAction::replace);s!=Status::ok) return Receipt::failure(s);
        return store_.replace_checked(request.catalog,request.preset_id,scene,[&]() noexcept {return check(request,CatalogAction::replace);});
    }
    [[nodiscard]] Receipt erase(CatalogRequest request) noexcept {
        if (auto s=check(request,CatalogAction::erase);s!=Status::ok) return Receipt::failure(s);
        return store_.erase_checked(request.catalog,request.preset_id,[&]() noexcept {return check(request,CatalogAction::erase);});
    }
private:
    template<class Endpoint>
    [[nodiscard]] AdmissionReceipt submit_reference(const Endpoint& endpoint,const OwnerCommand& command,std::uint64_t request_id) noexcept {
        static_assert(noexcept(endpoint.submit(command,request_id)));
        if (!valid_preset_reference(command)) return {Status::invalid};
        StoredOwnerCommand* vacant=nullptr;
        for (auto& record:references_) {
            if (!record.catalog_epoch || record.expires_us<=last_ || record.epoch!=command.epoch ||
                record.catalog_epoch!=command.preset.catalog_epoch || record.catalog_generation!=command.preset.generation) {
                if (!vacant) vacant=&record;
            } else if (same_reference(record,command)) return endpoint.submit(command,request_id);
        }
        if (!vacant) return {Status::busy};
        *vacant=StoredOwnerCommand(command);
        const auto receipt=endpoint.submit(command,request_id);
        if (receipt.status!=Status::ok) *vacant={};
        return receipt;
    }
    [[nodiscard]] static bool same_reference(const StoredOwnerCommand& record,const OwnerCommand& c) noexcept {
        if (record.peer.preset_id!=c.preset.id || record.catalog_epoch!=c.preset.catalog_epoch ||
            record.catalog_generation!=c.preset.generation || record.epoch!=c.epoch ||
            record.expires_us!=c.expires_us || record.peer.principal!=c.peer.principal ||
            record.peer.session!=c.peer.session || record.peer.transport!=c.peer.transport ||
            record.peer.operation!=c.operation) return false;
        const auto old=record.expand();
        return old.revision==c.revision && old.patch.power==c.patch.power && old.patch.brightness==c.patch.brightness &&
            old.patch.color==c.patch.color && old.patch.effect==c.patch.effect;
    }
    static constexpr bool is_native(ControlTransport t) noexcept {
        return t==ControlTransport::rest || t==ControlTransport::websocket;
    }
    [[nodiscard]] Status check(const CatalogRequest& r,CatalogAction action) noexcept {
        static_assert(noexcept(gate_.now_us()) && noexcept(gate_.epoch()) &&
                      noexcept(gate_.permits(r,action)) && noexcept(gate_.write_ready(r)));
        const auto t=r.peer.transport;
        const bool native=is_native(t);
        if (!r.peer.principal || !r.peer.session || (!native && t!=ControlTransport::mqtt && t!=ControlTransport::home_assistant))
            return Status::unauthorized;
        const bool selection=action==CatalogAction::select || action==CatalogAction::manual || action==CatalogAction::observe;
        if (!selection && !native) return Status::unauthorized;
        if (!gate_.permits(r,action)) return Status::unauthorized;
        if (!r.runtime_epoch || r.runtime_epoch!=gate_.epoch()) return Status::conflict;
        const auto now=gate_.now_us();
        if (clock_fault_ || now<last_) {clock_fault_=true;return Status::conflict;}
        last_=now;
        if (!max_ttl_ || now>=r.expires_us || r.expires_us-now>max_ttl_) return Status::timeout;
        if ((action==CatalogAction::create || action==CatalogAction::manual || action==CatalogAction::observe)!=(!r.preset_id)) return Status::invalid;
        if (!selection && !gate_.write_ready(r)) return Status::busy;
        return Status::ok;
    }
    Store& store_;Gate& gate_;
    const std::uint64_t max_ttl_;
    std::uint64_t last_{};
    bool clock_fault_{};
    [[no_unique_address]] std::array<StoredOwnerCommand,ReferenceSlots> references_{};
};

} // namespace luma::app
