#pragma once

// Actual RuntimeRoot, RuntimeControl, PresetCatalogAccess and bounded startup
// + shared fragment composition. Native transport, clock and medium fixtures
// do not certify TLS, durable storage, broker ACKs or optical state.
#include "mqtt_startup_commands.hpp"

struct StartupRootGate {
    RefFixture& f;
    bool live{true},scope{true},quiescent{},birth_scope{true};
    luma::network::PublicationTicket retired_ticket{};
    std::uint16_t retired_packet{};
    std::string_view retired_topic{};
    bool terminal{},advance_retirement{},revoke_retirement{},rollback_retirement{};
    unsigned retirement_checks{};
    bool publication_retired(luma::network::PublicationTicket ticket,std::uint16_t packet,std::string_view topic) noexcept {
        ++retirement_checks;
        if (advance_retirement) f.b.now=20;
        if (revoke_retirement) scope=false;
        if (rollback_retirement) f.b.now=0;
        return terminal && ticket==retired_ticket && packet==retired_packet && topic==retired_topic;
    }
    std::uint64_t now_us() const noexcept {return f.b.now;}
    bool verified(std::uint64_t session,const luma::network::MqttTopics&) const noexcept {return live && session==10;}
    bool closed(std::uint64_t session) const noexcept {return session==10 && quiescent;}
    bool ready(std::uint64_t session) const noexcept {return live && f.auth.live && session==10;}
    bool permits_publish(const CatalogRequest& r,luma::network::PublicationKind) const noexcept {
        return scope && r.peer.principal==1 && r.peer.session==10 && r.peer.transport==ha;
    }
    bool permits_publish(std::uint64_t session,luma::network::PublicationKind,std::string_view) const noexcept {return scope && session==10;}
    bool permits_subscribe(std::uint64_t session,luma::network::TopicRole,std::string_view) const noexcept {return scope && session==10;}
    bool permits_ingress(std::uint64_t session,luma::network::TopicRole role,std::string_view) const noexcept {return scope && session==10 && (role!=luma::network::TopicRole::birth || birth_scope);}
};
struct StartupRootPort {
    luma::network::PublicationTicket ticket{};
    luma::network::SubscriptionTicket sub{};
    luma::network::PublicationKind kind{};
    std::array<char,1200> bytes{};
    std::size_t size{};
    std::uint64_t deadline{};
    unsigned sends{},subs{};
    Result<std::uint16_t> publish(std::string_view,luma::network::PublicationView v) noexcept {
        if (v.payload.size()>bytes.size() || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::invalid);
        ++sends;ticket=v.ticket;kind=v.kind;size=v.payload.size();deadline=v.expires_us;
        for (std::size_t i=0;i<size;++i) bytes[i]=v.payload[i];
        return Result<std::uint16_t>::success(std::uint16_t{9});
    }
    Result<std::uint16_t> subscribe(std::string_view,luma::network::SubscriptionTicket t,unsigned qos) noexcept {
        ++subs;sub=t;return qos==1?Result<std::uint16_t>::success(std::uint16_t{9}):Result<std::uint16_t>::failure(Status::invalid);
    }
    std::string_view payload() const noexcept {return {bytes.data(),size};}
};
using StartupRootCommands=MqttStartupCommands<1200,256,RefRoot,RefAccess,StartupRootGate>;
static int startup_root_cases() {
    using namespace luma::network;
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok(),302);
    const auto& topics=*made.get();
    auto light=topics.topic(TopicRole::light_set),preset=topics.topic(TopicRole::preset_set);
    CHECK(light.ok() && preset.ok(),303);
    constexpr std::string_view on_bytes=R"({"state":"ON"})",preset_bytes="preset-0001",manual_bytes="Manual";
    auto drive=[](StartupRootCommands& c,StartupRootPort& port,std::span<char> scratch) noexcept {
        auto pub=[&]() noexcept {return c.stage(scratch)==ok && c.send(port)==ok && c.ack(port.ticket,9)==ok;};
        if(c.begin()!=ok || !pub()) return false;
        for(unsigned i=0;i<3;++i) if(c.subscribe(port)!=ok || c.suback(port.sub,9,1)!=ok) return false;
        return c.bind()==ok && pub() && pub() && pub() && pub() && c.stage(scratch)==ok && c.send(port)==ok;
    };
    for(unsigned mode=0;mode<9;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),304);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),305);
        if(mode==1) CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,306);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};std::array<char,1200> scratch{};
        const auto arrival=f.root.intent()->stamp;
        auto push=[&](std::uint64_t ord,std::string_view topic,std::string_view all,std::size_t offset,std::size_t count,ControlStamp stamp,bool retained=false) noexcept {
            return c.push_at_arrival(10,ord,topic,retained,all.size(),offset,all.substr(offset,count),stamp);
        };
        CHECK(push(1,light.get()->view(),on_bytes,0,on_bytes.size(),arrival).status==Status::unauthorized && !c.fragment_pending(),307);
        CHECK(drive(c,port,scratch) && c.phase()==BootstrapPhase::online && port.sends==6 && port.subs==3 && port.payload()=="online",308);
        CHECK(push(1,light.get()->view(),on_bytes,0,on_bytes.size(),arrival).status==Status::unauthorized && !f.root.intent()->requested_on,309);
        CHECK(c.ack(port.ticket,8)==Status::conflict && c.phase()==BootstrapPhase::online,310);
        CHECK(c.ack(port.ticket,9)==ok && c.phase()==BootstrapPhase::ready,311);
        if(mode==0 || mode==1) {
            const auto bytes=mode==0?preset_bytes:manual_bytes;
            CHECK(push(1,preset.get()->view(),bytes,0,3,arrival).status==ok && c.fragment_pending(),312);
            const auto r=push(1,preset.get()->view(),bytes,3,bytes.size()-3,arrival);
            CHECK(r.status==ok && r.complete && !c.fragment_pending(),313);
            CHECK(!f.root.intent()->requested_on && f.root.reported_selection(req.catalog.epoch,req.catalog.generation).id==(mode==0?0U:1U),314);
            CHECK(f.root.dispatch()==ok && f.root.commit_scene(0)==ok,315);
            CHECK(!f.root.intent()->requested_on && f.root.reported_selection(req.catalog.epoch,req.catalog.generation).id==(mode==0?1U:0U),316);
            CHECK(c.service()==Status::conflict && c.phase()==BootstrapPhase::close_required,317);
        } else if(mode==2) {
            CHECK(push(1,light.get()->view(),on_bytes,0,5,arrival).status==ok && c.fragment_pending(),318);
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,319);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,arrival.revision,off},1).status==ok,320);
            const auto r=push(1,light.get()->view(),on_bytes,5,on_bytes.size()-5,arrival);
            CHECK(r.status!=ok && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required && !f.root.intent()->requested_on,321);
            CHECK(f.root.step()==ok && f.finish(),322);
        } else if(mode==3) {
            CHECK(push(1,light.get()->view(),on_bytes,0,on_bytes.size(),arrival,true).status==Status::invalid && !c.fragment_pending(),323);
            CHECK(push(2,light.get()->view(),on_bytes,0,5,arrival).status==ok && c.fragment_pending(),324);
            gate.scope=false;
            CHECK(push(2,light.get()->view(),on_bytes,5,on_bytes.size()-5,arrival).status!=ok && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,325);
        } else if (mode<6) {
            CHECK(push(1,light.get()->view(),on_bytes,0,5,arrival).status==ok && c.fragment_pending(),331);
            const auto r=push(1,light.get()->view(),on_bytes,5,on_bytes.size()-5,arrival);
            CHECK(r.status==ok && r.complete && !c.fragment_pending() && !f.root.intent()->requested_on,332);
            if (mode==4) {
                CHECK(f.root.dispatch()==ok && f.root.intent()->requested_on,333);
                CHECK(f.root.commit_scene(80)==ok,334);
                const auto report=f.root.applied_light_report(f.root.epoch());
                CHECK(report.ok() && report.get()->lit && report.get()->lit->effective_brightness==80,335);
                CHECK(c.service()==Status::conflict && c.phase()==BootstrapPhase::close_required,336);
            } else {
                // Real queued command auth is independent of the bootstrap
                // owner. Native authority revocation is modeled explicitly.
                gate.live=false;f.auth.live=false;c.disconnect();
                CHECK(f.root.dispatch()==Status::unauthorized && !f.root.intent()->requested_on,337);
            }
        } else if (mode==6) {
            CHECK(push(1,light.get()->view(),on_bytes,0,5,arrival).status==ok && c.fragment_pending(),338);
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,339);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,arrival.revision,off},1).status==ok,340);
            CHECK(c.service()==Status::busy && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,341);
            CHECK(f.root.step()==ok && f.finish(),342);
        } else if (mode==7) {
            f.auth.live=false;
            CHECK(push(1,light.get()->view(),on_bytes,0,5,arrival).status==Status::unauthorized && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,343);
        } else {
            f.auth.live=false;
            CHECK(c.service()==Status::unauthorized && c.phase()==BootstrapPhase::close_required,344);
        }
        CHECK(c.confirm_closed(10)==Status::busy,326);
        CHECK(c.confirm_closed(11)==Status::conflict,327);
        gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && c.phase()==BootstrapPhase::closed,328);
        CHECK(push(3,light.get()->view(),on_bytes,0,on_bytes.size(),f.root.intent()->stamp).status==Status::unauthorized,329);
        CHECK(c.begin()!=ok && c.phase()==BootstrapPhase::closed,348);
        CHECK(f.retire(),330);
    }
    // An explicit local shutdown after a partially admitted native/legacy
    // command must revoke BOTH the shared fragment buffer and native capture.
    // The independent transport's quiescence remains unproven here.
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),744);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok &&
            c.phase()==BootstrapPhase::ready,745);
        const auto stamp=f.root.intent()->stamp;
        CHECK(c.push_at_arrival(10,1,light.get()->view(),false,on_bytes.size(),0,
            on_bytes.substr(0,5),stamp).status==ok && c.fragment_pending(),746);
        c.disconnect();
        CHECK(!c.fragment_pending() && c.native_callbacks_retired() &&
            c.phase()==BootstrapPhase::close_required && c.begin()==Status::conflict,747);
        gate.quiescent=true;
        CHECK(c.confirm_closed(10)==ok && f.retire(),748);
    }
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),345);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};
        c.disconnect();
        CHECK(c.begin()==Status::conflict && c.phase()==BootstrapPhase::closed,346);
        CHECK(f.retire(),347);
    }
    // Explicit in-session refresh: actual Root selection and applied report,
    // same native fixture, same immutable catalog and session deadline.
    for (unsigned mode=0;mode<11;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),350);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),351);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,352);
        const auto old=port.ticket;const auto arrival=f.root.intent()->stamp;
        auto push=[&](std::uint64_t ord,std::size_t offset,std::size_t count,ControlStamp stamp) noexcept {
            return c.push_at_arrival(10,ord,preset.get()->view(),false,preset_bytes.size(),offset,preset_bytes.substr(offset,count),stamp);
        };
        auto pub=[&]() noexcept {return c.stage(scratch)==ok && c.send(port)==ok && c.ack(port.ticket,9)==ok;};
        CHECK(push(1,0,3,arrival).status==ok && c.fragment_pending(),353);
        if (mode==9) {
            gate.scope=false;
            CHECK(c.refresh(1)==Status::unauthorized && c.phase()==BootstrapPhase::close_required && !c.fragment_pending(),379);
        } else if (mode==5) {
            CHECK(c.refresh(0)==Status::conflict && c.phase()==BootstrapPhase::close_required && !c.fragment_pending(),354);
        } else if (mode==6) {
            f.b.now=req.expires_us;
            CHECK(c.refresh(1)==Status::timeout && c.phase()==BootstrapPhase::close_required && !c.fragment_pending(),355);
            f.b.now-=1;
        } else {
            if (mode==0) CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,356);
            CHECK(c.refresh(1)==ok && c.phase()==BootstrapPhase::offline && !c.fragment_pending(),357);
            CHECK(c.refresh(1)==Status::conflict && c.resume(1)==Status::conflict,358);
            CHECK(push(2,0,preset_bytes.size(),f.root.intent()->stamp).status==Status::unauthorized,359);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="offline" && port.ticket.sequence>old.sequence,360);
            CHECK(c.ack(old,9)==Status::conflict && c.phase()==BootstrapPhase::offline,361);
            CHECK(c.ack(port.ticket,9)==ok && c.phase()==BootstrapPhase::light_config && port.subs==3,362);
            if (mode==4) {
                CHECK(f.access.create(f.request(0),*p.get()).ok() && c.bind()==Status::conflict && c.phase()==BootstrapPhase::close_required,363);
            } else {
                if (mode==8) CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,380);
                if (mode==10) {
                    auto ep=f.root.endpoint({rest,1,10});CHECK(ep,381);
                    CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,arrival.revision,on},1).status==ok,382);
                    CHECK(f.root.dispatch()==ok && f.root.commit_scene(80)==ok,383);
                }
                CHECK(c.bind()==ok && pub() && pub(),364);
                CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload().find(mode==10?"\"state\":\"ON\"":"\"state\":\"OFF\"")!=std::string_view::npos && c.ack(port.ticket,9)==ok,384);
                CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()==((mode==0 || mode==8)?"preset-0001":"Manual"),365);
                if (mode==3) {
                    CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,366);
                    CHECK(c.ack(port.ticket,9)==Status::conflict && c.phase()==BootstrapPhase::close_required,367);
                } else {
                    CHECK(c.ack(port.ticket,9)==ok && pub() && c.phase()==BootstrapPhase::ready && port.payload()=="online",368);
                    CHECK(push(2,0,preset_bytes.size(),f.root.intent()->stamp).status==Status::unauthorized,369);
                    if (mode==2) {
                        gate.live=false;CHECK(c.resume(2)==Status::conflict && c.phase()==BootstrapPhase::close_required,370);
                    } else if (mode==7) {
                        CHECK(c.resume(0)==Status::conflict && c.phase()==BootstrapPhase::close_required,371);
                    } else {
                        CHECK(c.resume(2)==ok && c.service()==ok,372);
                        CHECK(push(2,0,preset_bytes.size(),f.root.intent()->stamp).status==Status::conflict,373);
                        CHECK(push(3,0,preset_bytes.size(),f.root.intent()->stamp).status==ok && f.root.dispatch()==ok && f.root.commit_scene(mode==10?80:0)==ok,374);
                        CHECK(f.root.intent()->requested_on==(mode==10),375);
                        CHECK(c.refresh(3)==ok && pub() && c.bind()==ok && pub() && pub() && pub() && pub() && pub(),376);
                        CHECK(c.resume(3)==ok && port.subs==3 && port.sends==18,377);
                        c.disconnect();
                    }
                }
            }
        }
        gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),378);
    }
    for (unsigned mode=0;mode<9;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),390);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),391);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,392);
        const auto old=port.ticket;
        auto push=[&](std::uint64_t ord,std::size_t offset,std::size_t count) noexcept {
            return c.push_at_arrival(10,ord,preset.get()->view(),false,preset_bytes.size(),offset,preset_bytes.substr(offset,count),f.root.intent()->stamp);
        };
        if (mode==0) {
            CHECK(c.refresh_states(0)==ok && c.phase()==BootstrapPhase::ready && port.sends==6 && c.resume(0)==Status::conflict,393);
            CHECK(c.service()==ok && push(1,0,preset_bytes.size()).status==ok,394);
        } else if (mode==1) {
            CHECK(f.access.create(f.request(0),*p.get()).ok(),395);
            CHECK(c.refresh_states(0)==Status::conflict && c.phase()==BootstrapPhase::close_required,396);
        } else if (mode==2) {
            gate.scope=false;
            CHECK(c.refresh_states(0)==Status::unauthorized && c.phase()==BootstrapPhase::close_required,397);
        } else {
            CHECK(push(1,0,3).status==ok && c.fragment_pending(),398);
            if(mode==8) {
                auto ep=f.root.endpoint({rest,1,10});CHECK(ep,399);
                CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,on},1).status==ok,400);
                CHECK(f.root.dispatch()==ok && f.root.commit_scene(80)==ok,401);
            } else {
                CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,402);
            }
            CHECK(c.refresh_states(1)==ok && c.phase()==BootstrapPhase::light_state && !c.fragment_pending(),403);
            CHECK(push(2,0,preset_bytes.size()).status==Status::unauthorized && c.resume(2)==Status::conflict,404);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.ticket.sequence>old.sequence && port.kind==PublicationKind::light_state,405);
            CHECK(port.payload().find(mode==8?"\"state\":\"ON\"":"\"state\":\"OFF\"")!=std::string_view::npos,406);
            CHECK(c.ack(old,9)==Status::conflict && c.phase()==BootstrapPhase::light_state,407);
            if (mode==3) {
                CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,408);
                CHECK(c.ack(port.ticket,9)==Status::conflict && c.phase()==BootstrapPhase::close_required,409);
            } else if (mode==4) {
                f.b.now=req.expires_us;
                CHECK(c.ack(port.ticket,9)==Status::timeout && c.phase()==BootstrapPhase::close_required,410);
                f.b.now-=1;
            } else {
                CHECK(c.ack(port.ticket,9)==ok && c.phase()==BootstrapPhase::preset_state,411);
                CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.kind==PublicationKind::preset_state && port.payload()==(mode==8?"Manual":"preset-0001"),412);
                CHECK(c.ack(port.ticket,9)==ok && c.phase()==BootstrapPhase::ready && port.sends==8 && port.subs==3,413);
                CHECK(push(2,0,preset_bytes.size()).status==Status::unauthorized,414);
                if (mode==5) {
                    gate.live=false;CHECK(c.resume(2)==Status::conflict && c.phase()==BootstrapPhase::close_required,415);
                } else if (mode==6) {
                    CHECK(c.resume(0)==Status::conflict && c.phase()==BootstrapPhase::close_required,416);
                } else {
                    CHECK(c.resume(2)==ok && c.service()==ok,417);
                    CHECK(push(2,0,preset_bytes.size()).status==Status::conflict,418);
                    CHECK(c.refresh_states(2)==ok && c.phase()==BootstrapPhase::ready && port.sends==8,419);
                    CHECK(push(3,0,preset_bytes.size()).status==ok && f.root.dispatch()==ok && f.root.commit_scene(mode==8?80:0)==ok,420);
                }
            }
        }
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),421);
    }
    // Opt-in cadence and shorter per-publication TTL on actual Root.
    for (unsigned mode=0;mode<13;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),430);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),431);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000,{20,mode==0?0U:100U}};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && port.deadline==20 && c.ack(port.ticket,9)==ok,432);
        auto tick=[&](std::uint64_t floor=0) noexcept {return c.service_cadenced(floor,port,scratch);};
        auto push=[&](std::uint64_t ord,std::size_t offset,std::size_t count) noexcept {
            return c.push_at_arrival(10,ord,preset.get()->view(),false,preset_bytes.size(),offset,preset_bytes.substr(offset,count),f.root.intent()->stamp);
        };
        if (mode==0) {
            CHECK(tick()==Status::invalid && c.phase()==BootstrapPhase::ready && port.sends==6,433);
        } else if (mode==1 || mode==2 || mode==3 || mode==4 || mode==5) {
            const auto reads=f.medium.reads;
            CHECK(tick(1)==ok && port.sends==6 && f.medium.reads==reads+2,434);
            if (mode==1) {
                const auto before=f.medium.reads;
                f.b.now=99;CHECK(tick(8)==ok && c.phase()==BootstrapPhase::ready && port.sends==6,435);
                CHECK(f.medium.reads==before+1,471);
                std::printf("cadence fixture: no-op=%u early-service=%u medium reads\n",before-reads,f.medium.reads-before);
                // Cooldown is ordinary service, not an arrival fence or a new observation bind.
                CHECK(push(2,0,3).status==ok && c.fragment_pending(),436);
                f.b.now=100;CHECK(tick(9)==ok && c.fragment_pending() && port.sends==6,437);
                CHECK(push(2,3,preset_bytes.size()-3).status==ok && !c.fragment_pending(),438);
            } else if (mode==2) {
                CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,439);
                f.b.now=99;CHECK(tick(2)==Status::conflict && c.phase()==BootstrapPhase::close_required,440);
            } else if (mode==3) {
                gate.live=false;f.b.now=1;CHECK(tick()==Status::unauthorized && c.phase()==BootstrapPhase::close_required,441);
            } else if (mode==4) {
                f.b.now=50;CHECK(tick()==ok,442);f.b.now=49;
                CHECK(tick()==Status::conflict && c.phase()==BootstrapPhase::close_required,443);
            } else {
                f.b.now=req.expires_us;CHECK(tick()==Status::timeout && c.phase()==BootstrapPhase::close_required,444);
            }
        } else {
            CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,445);
            const auto old=port.ticket;const auto before=f.medium.reads;
            CHECK(tick(1)==ok && c.phase()==BootstrapPhase::light_state && port.sends==6,446);
            if(mode==11) {
                CHECK(c.service_cadenced(1,port,{})==Status::resource_limit && c.phase()==BootstrapPhase::close_required && port.sends==6,447);
            } else {
                CHECK(tick(1)==ok && port.sends==7 && port.kind==PublicationKind::light_state && port.deadline==20,448);
                CHECK(c.ack(old,9)==Status::conflict && c.phase()==BootstrapPhase::light_state,449);
                CHECK(tick(2)==ok && port.sends==7,450);
                if(mode==7) {
                    f.b.now=20;CHECK(c.ack(port.ticket,8)==Status::conflict && c.phase()==BootstrapPhase::light_state,451);
                    CHECK(c.ack(port.ticket,9)==Status::timeout && c.phase()==BootstrapPhase::close_required,452);
                } else if(mode==8) {
                    f.b.now=20;CHECK(tick(2)==Status::timeout && c.phase()==BootstrapPhase::close_required && port.sends==7,453);
                } else if(mode==9) {
                    CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,454);
                    CHECK(c.ack(port.ticket,9)==Status::conflict && c.phase()==BootstrapPhase::close_required,455);
                } else {
                    f.b.now=10;CHECK(c.ack(port.ticket,9)==ok && c.phase()==BootstrapPhase::preset_state,456);
                    CHECK(tick(2)==ok && port.sends==8 && port.deadline==30 && port.payload()=="preset-0001",457);
                    CHECK(c.ack(port.ticket,9)==ok && c.phase()==BootstrapPhase::ready,458);
                    CHECK(push(2,0,preset_bytes.size()).status==Status::unauthorized,459);
                    if (mode==10) gate.live=false;
                    if (mode==10) {
                        CHECK(tick(3)==Status::conflict && c.phase()==BootstrapPhase::close_required,460);
                    } else {
                        if (mode==12) {
                            CHECK(c.resume(3)==ok && tick(3)==ok,470);
                        } else CHECK(tick(3)==ok && c.phase()==BootstrapPhase::ready && port.sends==8,461);
                        if (mode==6) std::printf("cadence fixture: changed pair through resume=%u medium reads (one pending service included)\n",f.medium.reads-before);
                        CHECK(push(3,0,preset_bytes.size()).status==Status::conflict,462);
                        // Changes between poll attempts coalesce to the latest applied snapshot.
                        CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,463);
                        CHECK(f.select(1,2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,464);
                        CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,465);
                        f.b.now=100;CHECK(tick(3)==ok && c.phase()==BootstrapPhase::light_state,466);
                        CHECK(tick(3)==ok && c.ack(port.ticket,9)==ok && tick(3)==ok && port.payload()=="Manual",467);
                        CHECK(c.ack(port.ticket,9)==ok && tick(3)==ok && port.sends==10 && port.subs==3,468);
                    }
                }
            }
        }
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),469);
    }
    // Repair at a proven local boundary: no outstanding native submission.
    for (unsigned mode=0;mode<15;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),480);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),481);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000,{20,100}};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,482);
        const auto old=port.ticket;
        auto pub=[&]() noexcept {return c.stage(scratch)==ok && c.send(port)==ok && c.ack(port.ticket,9)==ok;};
        auto push=[&](std::uint64_t ord) noexcept {
            return c.push_at_arrival(10,ord,preset.get()->view(),false,preset_bytes.size(),0,preset_bytes,f.root.intent()->stamp);
        };
        if (mode>=13) {
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,508);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,on},1).status==ok,509);
            CHECK(f.root.dispatch()==ok && f.root.commit_scene(80)==ok,510);
        } else CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,483);
        CHECK((mode==0?c.service_cadenced(1,port,scratch):c.refresh_states(1))==ok && c.phase()==BootstrapPhase::light_state,484);
        if (mode==1 || mode==2 || mode==5 || mode==10 || mode>=13) CHECK(c.stage(scratch)==ok,485);
        if (mode==2) CHECK(c.send(port)==ok,486);
        if (mode==3 || mode==11 || mode==12) CHECK(pub() && c.phase()==BootstrapPhase::preset_state,487);
        if (mode==3 || mode==12) CHECK(c.stage(scratch)==ok,506);
        if (mode==12) CHECK(c.send(port)==ok,507);
        if (mode>=13) {
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,511);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,off},2).status==ok,512);
            if (mode==13) CHECK(f.root.step()==ok && f.finish(),513);
        } else if (mode!=9) CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,488);
        if (mode==4) gate.scope=false;
        if (mode==5) f.b.now=20;
        if (mode==6) CHECK(f.access.create(f.request(0),*p.get()).ok(),489);
        if (mode==8) gate.live=false;
        const auto sends=port.sends;
        const auto status=c.repair_states(mode==7?0:2);
        if (mode==0 || mode==1 || mode==3 || mode==10 || mode==11 || mode==13) {
            CHECK(status==ok && c.phase()==BootstrapPhase::offline && port.sends==sends,490);
            CHECK(push(3).status==Status::unauthorized && c.resume(3)==Status::conflict,491);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="offline" && port.subs==3,492);
            const auto skipped=mode==0?0U:mode==3?2U:1U;
            CHECK(port.ticket.sequence==old.sequence+skipped+1,493);
            CHECK(c.ack({10,port.ticket.sequence-1},9)==Status::conflict && c.phase()==BootstrapPhase::offline,494);
            CHECK(c.ack(port.ticket,9)==ok && c.bind()==ok && pub() && pub(),495);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload().find("\"state\":\"OFF\"")!=std::string_view::npos && c.ack(port.ticket,9)==ok,514);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="Manual" && c.ack(port.ticket,9)==ok && pub(),496);
            CHECK(c.phase()==BootstrapPhase::ready && push(3).status==Status::unauthorized && c.resume(3)==ok,497);
            CHECK(push(3).status==Status::conflict && !f.root.intent()->requested_on,498);
            if (mode==10) {
                CHECK(f.select(1,2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,499);
                CHECK(c.refresh_states(3)==ok && f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,500);
                CHECK(c.repair_states(4)==Status::conflict && c.phase()==BootstrapPhase::close_required,501);
            }
        } else {
            CHECK(status==(mode==4 || mode==8?Status::unauthorized:mode==5?Status::timeout:mode==14?Status::busy:Status::conflict),502);
            CHECK(c.phase()==BootstrapPhase::close_required && port.sends==sends && push(3).status==Status::unauthorized,503);
            if (mode==2 || mode==12) CHECK(c.ack(port.ticket,9)==Status::conflict,504);
            if (mode==14) CHECK(f.root.step()==ok && f.finish(),515);
        }
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),505);
    }
    // Native receipt retirement is a separate trusted fixture fact, not
    // inferred from a matched packet or normal PUBACK. Keep ingress closed.
    for (unsigned mode=0;mode<20;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),520);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),521);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000,{20,100}};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,522);
        auto pub=[&]() noexcept {return c.stage(scratch)==ok && c.send(port)==ok && c.ack(port.ticket,9)==ok;};
        auto push=[&](std::uint64_t ord) noexcept {
            return c.push_at_arrival(10,ord,preset.get()->view(),false,preset_bytes.size(),0,preset_bytes,f.root.intent()->stamp);
        };
        if (mode>=18) {
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,556);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,on},1).status==ok,557);
            CHECK(f.root.dispatch()==ok && f.root.commit_scene(80)==ok,558);
        } else CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,523);
        CHECK(c.service_cadenced(1,port,scratch)==ok && c.phase()==BootstrapPhase::light_state,524);
        if (mode==1) CHECK(pub() && c.phase()==BootstrapPhase::preset_state,525);
        CHECK(c.stage(scratch)==ok,526);
        if (mode==12) {
            CHECK(c.ack_repair({10,7},9,99)==Status::conflict && c.phase()==BootstrapPhase::light_state && gate.retirement_checks==0,527);
        }
        CHECK(c.send(port)==ok,528);
        const auto sent=port.ticket;const auto sends=port.sends;
        const auto exact=topics.topic(mode==1?TopicRole::preset_state:TopicRole::light_state);CHECK(exact.ok(),529);
        gate.retired_ticket=sent;gate.retired_packet=9;gate.retired_topic=exact.get()->view();gate.terminal=mode!=2;
        if (mode>=18) {
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,559);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,off},2).status==ok,560);
            if (mode==18) CHECK(f.root.step()==ok && f.finish(),561);
        } else if (mode!=3) CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,530);
        // Unmatched ACKs must be inert even with a bogus receive cutoff.
        CHECK(c.ack_repair({10,sent.sequence-1},9,99)==Status::conflict &&
              c.ack_repair(sent,8,99)==Status::conflict && c.ack_repair({11,sent.sequence},9,99)==Status::conflict &&
              gate.retirement_checks==0 && port.sends==sends,531);
        if (mode==4) gate.scope=false;
        if (mode==5) f.b.now=20;
        if (mode==6) CHECK(f.access.create(f.request(0),*p.get()).ok(),532);
        if (mode==7) gate.live=false;
        if (mode==8) gate.retired_packet=8;
        if (mode==9) gate.retired_topic="wrong/topic";
        if (mode==10) gate.advance_retirement=true;
        if (mode==15) gate.revoke_retirement=true;
        if (mode==16) {f.b.now=10;gate.rollback_retirement=true;}
        if (mode==17) f.auth.live=false;
        if (mode==13) {f.b.now=10;CHECK(c.service()==Status::conflict && c.phase()==BootstrapPhase::close_required,543);}
        if (mode==14) {
            // A stale normal ACK still closes even with terminal proof.
            CHECK(c.ack(sent,9)==Status::conflict && c.phase()==BootstrapPhase::close_required && gate.retirement_checks==0,544);
        } else if (mode!=13) {
            const auto status=c.ack_repair(sent,9,mode==11?0:2);
            if (mode==0 || mode==1 || mode==12 || mode==18) {
                CHECK(status==ok && c.phase()==BootstrapPhase::offline && gate.retirement_checks==1 && port.sends==sends,533);
                CHECK(push(3).status==Status::unauthorized && c.resume(3)==Status::conflict,534);
                CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="offline" && port.ticket.sequence==sent.sequence+1,535);
                CHECK(c.ack_repair(sent,9,99)==Status::conflict && c.ack(sent,9)==Status::conflict,536);
                CHECK(c.ack(port.ticket,9)==ok && c.bind()==ok && pub() && pub() && pub(),537);
                CHECK(port.payload().find("\"state\":\"OFF\"")!=std::string_view::npos,562);
                CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="Manual" && c.ack(port.ticket,9)==ok && pub(),538);
                CHECK(c.phase()==BootstrapPhase::ready && push(3).status==Status::unauthorized && c.resume(3)==ok && port.subs==3,539);
                CHECK(push(3).status==Status::conflict && !f.root.intent()->requested_on,540);
                if (mode!=18) {
                    // The same shared budget prevents a second ACK repair.
                    CHECK(f.select(1,2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok && c.refresh_states(3)==ok,545);
                    CHECK(c.stage(scratch)==ok && c.send(port)==ok && f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,546);
                    gate.retired_ticket=port.ticket;CHECK(c.ack_repair(port.ticket,9,4)==Status::conflict && c.phase()==BootstrapPhase::close_required,547);
                }
            } else {
                CHECK(status==(mode==4 || mode==7 || mode==15 || mode==17?Status::unauthorized:mode==5 || mode==10?Status::timeout:mode==19?Status::busy:Status::conflict),541);
                CHECK(c.phase()==BootstrapPhase::close_required && port.sends==sends && push(3).status==Status::unauthorized,542);
                if (mode==19) CHECK(gate.retirement_checks==0 && f.root.step()==ok && f.finish(),563);
            }
        }
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),548);
    }
    // Birth is only a coalesced publication hint, not a light command.
    for (unsigned mode=0;mode<12;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),570);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),571);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000,{20,mode==8?0U:100U}};
        std::array<char,1200> scratch{};
        auto birth=topics.topic(TopicRole::birth);CHECK(birth.ok(),572);
        auto notify=[&](std::uint64_t ord) noexcept {return c.birth_at_arrival(10,ord,birth.get()->view(),"online");};
        auto tick=[&](std::uint64_t floor) noexcept {return c.service_cadenced(floor,port,scratch);};
        auto pub=[&]() noexcept {return c.stage(scratch)==ok && c.send(port)==ok && c.ack(port.ticket,9)==ok;};
        auto push=[&](std::uint64_t ord,std::size_t offset,std::size_t count) noexcept {
            return c.push_at_arrival(10,ord,preset.get()->view(),false,preset_bytes.size(),offset,preset_bytes.substr(offset,count),f.root.intent()->stamp);
        };
        CHECK(notify(1)==(mode==8?Status::invalid:Status::unauthorized),573);
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,574);
        if (mode==8) CHECK(notify(1)==Status::invalid && port.sends==6,575);
        else {
            CHECK(tick(0)==ok && port.sends==6 && c.phase()==BootstrapPhase::ready,576);
            CHECK(c.birth_at_arrival(11,99,birth.get()->view(),"online")==Status::unauthorized,577);
            CHECK(c.birth_at_arrival(10,99,light.get()->view(),"online")==Status::unauthorized,578);
            CHECK(c.birth_at_arrival(10,99,birth.get()->view(),"offline")==Status::invalid,579);
            gate.birth_scope=false;CHECK(notify(99)==Status::unauthorized,580);gate.birth_scope=true;
            CHECK(notify(1)==ok && notify(1)==Status::conflict && notify(2)==ok,581);
            CHECK(push(2,0,preset_bytes.size()).status==Status::conflict,582);
            if (mode==1) {
                CHECK(push(3,0,3).status==ok && c.fragment_pending(),583);
                CHECK(notify(4)==Status::busy && c.fragment_pending(),584);
                f.b.now=100;CHECK(tick(4)==ok && c.fragment_pending() && port.sends==6,585);
                CHECK(push(3,3,preset_bytes.size()-3).status==ok && !c.fragment_pending(),586);
                CHECK(f.root.dispatch()==ok && f.root.commit_scene(0)==ok,587);
            } else if (mode==2) gate.birth_scope=false;
            else if (mode==3) gate.live=false;
            else if (mode==4) f.b.now=req.expires_us;
            else if (mode==5) {f.b.now=50;CHECK(tick(2)==ok,588);f.b.now=49;}
            else if (mode==6) CHECK(f.access.create(f.request(0),*p.get()).ok(),589);
            if (mode==0 || mode==7) {f.b.now=99;CHECK(tick(2)==ok && port.sends==6 && c.phase()==BootstrapPhase::ready,590);}
            if (mode!=4 && mode!=5) f.b.now=100;
            unsigned sent_before=6;
            Status status;
            if (mode==9) status=c.refresh(4);
            else if (mode>=10) {
                CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok && c.refresh_states(4)==ok,604);
                if (mode==11) {
                    CHECK(c.stage(scratch)==ok && c.send(port)==ok,605);
                    sent_before=7;
                }
                CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,606);
                if (mode==11) {
                    auto exact=topics.topic(TopicRole::light_state);CHECK(exact.ok(),607);
                    gate.terminal=true;gate.retired_ticket=port.ticket;gate.retired_packet=9;gate.retired_topic=exact.get()->view();
                    status=c.ack_repair(port.ticket,9,4);
                } else status=c.repair_states(4);
            } else status=tick(mode==7?1:4);
            if (mode==0 || mode==1 || mode==6 || mode>=9) {
                CHECK(status==ok && c.phase()==BootstrapPhase::offline && port.sends==sent_before,591);
                CHECK(notify(5)==Status::unauthorized && push(5,0,preset_bytes.size()).status==Status::unauthorized,592);
                const auto old=port.ticket;
                CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="offline" && port.ticket.sequence==old.sequence+1,593);
                CHECK(c.ack(old,9)==Status::conflict && c.ack(port.ticket,9)==ok,594);
                if (mode==6) CHECK(c.bind()==Status::conflict && c.phase()==BootstrapPhase::close_required,595);
                else {
                    CHECK(c.bind()==ok && pub() && pub() && pub() && pub() && pub(),596);
                    CHECK(c.phase()==BootstrapPhase::ready && port.sends==sent_before+6 && port.subs==3 && c.resume(5)==ok,597);
                    CHECK(!f.root.intent()->requested_on && notify(5)==Status::conflict,598);
                    CHECK(f.root.reported_selection(req.catalog.epoch,req.catalog.generation).id==(mode==1?1U:0U),599);
                    // Both original notifications were coalesced, no repeat cycle.
                    f.b.now=200;CHECK(tick(5)==ok && c.phase()==BootstrapPhase::ready && port.sends==sent_before+6,600);
                }
            } else {
                CHECK(status==(mode==2 || mode==3?Status::unauthorized:mode==4?Status::timeout:Status::conflict),601);
                CHECK(c.phase()==BootstrapPhase::close_required && port.sends==6 && !f.root.intent()->requested_on,602);
            }
            if (mode==4) f.b.now-=1;
        }
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),603);
    }
    // Real Root native event-shaped command boundary; no ESP-MQTT fixture
    // claims actual capture. Omitted continuation topic is role-derived only.
    for (unsigned mode=0;mode<12;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),610);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),611);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000,{20,100}};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,612);
        const auto arrival=f.root.intent()->stamp;
        const bool is_light=mode==0 || mode==4 || mode==6 || mode==7 || mode==10;
        const auto bytes=is_light?on_bytes:preset_bytes;
        const auto topic=is_light?light.get()->view():preset.get()->view();
        auto push=[&](std::uint64_t session,std::uint64_t ord,std::string_view name,std::size_t offset,
                std::size_t count,ControlStamp stamp,bool retained=false) noexcept {
            return c.push_native_at_arrival(session,ord,name,retained,bytes.size(),offset,bytes.substr(offset,count),stamp);
        };
        if (mode==2) {
            CHECK(push(10,1,{},0,3,arrival).status==Status::unauthorized && !c.fragment_pending(),613);
            CHECK(push(10,1,topic,0,3,arrival).status==Status::conflict,614);
        } else {
            CHECK(push(10,2,topic,0,3,arrival).status==ok && c.fragment_pending(),615);
            if (mode==3) {
                CHECK(push(11,2,{},3,bytes.size()-3,arrival).status==Status::unauthorized && c.fragment_pending(),616);
                CHECK(push(10,1,{},3,bytes.size()-3,arrival).status==Status::conflict && c.fragment_pending(),617);
            }
            if (mode==4) {
                CHECK(push(10,2,preset.get()->view(),3,bytes.size()-3,arrival).status!=ok && !c.fragment_pending(),618);
            } else if (mode==5) {
                CHECK(push(10,3,{},3,bytes.size()-3,arrival).status==Status::conflict && !c.fragment_pending(),619);
                CHECK(push(10,2,{},3,bytes.size()-3,arrival).status==Status::conflict,620);
            } else if (mode==6) {
                auto wrong=arrival;++wrong.revision;
                CHECK(push(10,2,{},3,bytes.size()-3,wrong).status==Status::conflict && !c.fragment_pending(),621);
            } else if (mode==7) {
                CHECK(push(10,2,{},3,bytes.size()-3,arrival,true).status==Status::invalid && !c.fragment_pending(),622);
            } else if (mode==8) {
                CHECK(c.refresh(2)==ok && !c.fragment_pending(),623);
                CHECK(push(10,2,{},3,bytes.size()-3,arrival).status==Status::unauthorized,624);
            } else if (mode==9) {
                CHECK(push(10,2,{},4,bytes.size()-4,arrival).status==Status::conflict && !c.fragment_pending(),625);
            } else if (mode==10) {
                auto ep=f.root.endpoint({rest,1,10});CHECK(ep,626);
                CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,arrival.revision,off},1).status==ok,627);
                CHECK(push(10,2,{},3,bytes.size()-3,arrival).status!=ok && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,628);
                CHECK(f.root.step()==ok && f.finish(),629);
            } else if (mode==11) {
                gate.scope=false;
                CHECK(push(10,2,{},3,bytes.size()-3,arrival).status!=ok && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,630);
            } else {
                CHECK(push(10,2,{},3,2,arrival).status==ok && c.fragment_pending(),631);
                const auto receipt=push(10,2,{},5,bytes.size()-5,arrival);
                CHECK(receipt.status==ok && receipt.complete && !c.fragment_pending(),632);
                CHECK(push(10,2,{},5,bytes.size()-5,arrival).status==Status::conflict,633);
                CHECK(!f.root.intent()->requested_on && f.root.dispatch()==ok && c.phase()==BootstrapPhase::ready,634);
                CHECK(f.root.commit_scene(is_light?80:0)==ok,635);
                CHECK(f.root.intent()->requested_on==is_light,636);
                if (!is_light) CHECK(f.root.reported_selection(req.catalog.epoch,req.catalog.generation).id==1,637);
            }
        }
        if (mode>=2 && mode!=3) CHECK(!f.root.intent()->requested_on,638);
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),639);
    }
    // Native signed data event boundary. Malformed lengths must not create
    // views; old identities remain inert and a rejected current ordinal burns.
    for (unsigned mode=0;mode<15;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),640);
        auto p=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(p.ok() && f.access.create(f.request(0),*p.get()).ok(),641);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};
        std::array<char,1200> scratch{};
        const auto stamp=f.root.intent()->stamp;
        const auto bytes=mode==0?on_bytes:preset_bytes;
        const auto name=mode==0?light.get()->view():preset.get()->view();
        const auto n=static_cast<int>(bytes.size());
        const auto t=static_cast<int>(name.size());
        auto push=[&](std::uint64_t session,std::uint64_t ord,const char* topic,int len,int total,int offset,
                const char* data,int size) noexcept {
            return c.push_native_data_at_arrival(session,ord,topic,len,false,total,offset,data,size,stamp);
        };
        CHECK(push(10,1,nullptr,-1,-1,-1,nullptr,-1).status==Status::unauthorized,642);
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,643);
        if (mode==2) {
            CHECK(push(10,1,nullptr,1,n,0,bytes.data(),3).status==Status::invalid && !c.fragment_pending(),644);
            CHECK(push(10,1,name.data(),t,n,0,bytes.data(),3).status==Status::conflict,645);
        } else {
            CHECK(push(10,2,name.data(),t,n,0,bytes.data(),3).status==ok && c.fragment_pending(),646);
            if (mode==3) {
                CHECK(push(11,2,nullptr,-1,-1,-1,nullptr,-1).status==Status::unauthorized && c.fragment_pending(),647);
                CHECK(push(10,1,nullptr,-1,-1,-1,nullptr,-1).status==Status::conflict && c.fragment_pending(),648);
            }
            if (mode==14) {
                CHECK(c.refresh(2)==ok && !c.fragment_pending(),649);
                CHECK(push(10,3,nullptr,0,n,3,bytes.data()+3,n-3).status==Status::unauthorized,650);
            } else if (mode>=4) {
                const int topic_len=mode==4?-1:mode==5?97:0;
                const int total=mode==6?-1:mode==7?257:n;
                const int offset=mode==8?-1:mode==9?n+1:3;
                const int size=mode==10?-1:mode==11?0:mode==12?n: n-3;
                const char* data=mode==13?nullptr:bytes.data()+3;
                CHECK(push(10,2,nullptr,topic_len,total,offset,data,size).status==Status::invalid && !c.fragment_pending(),651);
                CHECK(push(10,2,name.data(),t,n,0,bytes.data(),3).status==Status::conflict,652);
            } else {
                const auto received=push(10,2,nullptr,0,n,3,bytes.data()+3,n-3);
                CHECK(received.status==ok && received.complete && !c.fragment_pending(),653);
                CHECK(!f.root.intent()->requested_on && f.root.dispatch()==ok,654);
                CHECK(f.root.commit_scene(mode==0?80:0)==ok && f.root.intent()->requested_on==(mode==0),655);
                if (mode!=0) CHECK(f.root.reported_selection(req.catalog.epoch,req.catalog.generation).id==1,656);
            }
        }
        if (mode>=2 && mode!=3) CHECK(!f.root.intent()->requested_on,657);
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),658);
    }
    // Synchronous native capture against actual Root; native SDK and broker
    // remain fixtures. This group requires full source host execution.
    for (unsigned mode=0;mode<8;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),659);
        auto encoded=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(encoded.ok() && f.access.create(f.request(0),*encoded.get()).ok(),660);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};
        std::array<char,1200> scratch{};
        const auto body=mode==4?on_bytes:preset_bytes;
        const auto route=mode==4?light.get()->view():preset.get()->view();
        const auto size=static_cast<int>(body.size());
        NativeMqttData head{10,42,1,{route.data(),route.size()},{body.data(),3},static_cast<int>(route.size()),3,size,0,false};
        NativeMqttData tail{10,42,1,{}, {body.data()+3,body.size()-3},0,size-3,size,3,false};
        if (mode==0) {
            CHECK(c.receive_native_data(head).status==Status::unauthorized && c.native_receive_floor()==1,661);
        }
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,662);
        if (mode==0) CHECK(c.receive_native_data(tail).status==Status::conflict && c.native_receive_floor()==1,663);
        const auto prior=c.native_receive_floor();
        CHECK(c.receive_native_data(head).status==ok && c.fragment_pending() && c.native_receive_floor()==prior+1,664);
        if (mode==1) {
            tail.session=11;
            CHECK(c.receive_native_data(tail).status==Status::unauthorized && c.fragment_pending() && c.native_receive_floor()==prior+1,665);
            tail.session=10;
        }
        if (mode<2) {
            const auto receipt=c.receive_native_data(tail);
            CHECK(receipt.status==ok && receipt.complete && !c.fragment_pending() && c.native_receive_floor()==prior+1,666);
            CHECK(!f.root.intent()->requested_on && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,667);
            CHECK(f.root.reported_selection(req.catalog.epoch,req.catalog.generation).id==1,668);
        } else if (mode==2 || mode==3) {
            if (mode==2) ++tail.packet_id;
            else tail.data=tail.data.first(1);
            CHECK(c.receive_native_data(tail).status==Status::invalid && !c.fragment_pending() && c.native_receive_floor()==prior+1,669);
            CHECK(c.receive_native_data(tail).status==Status::conflict,670);
        } else if (mode==4) {
            const auto original=f.root.intent()->stamp;
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,671);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,original.revision,off},1).status==ok,672);
            CHECK(c.receive_native_data(tail).status!=ok && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,673);
            CHECK(f.root.step()==ok && f.finish(),674);
        } else if (mode==5) {
            gate.scope=false;
            CHECK(c.receive_native_data(tail).status!=ok && !c.fragment_pending() && c.phase()==BootstrapPhase::close_required,675);
        } else if (mode==6) {
            CHECK(c.refresh(c.native_receive_floor())==ok && !c.fragment_pending(),676);
            CHECK(c.receive_native_data(head).status==Status::unauthorized && c.native_receive_floor()==prior+2,677);
            CHECK(c.receive_native_data(tail).status==Status::unauthorized && c.native_receive_floor()==prior+2,678);
        } else {
            CHECK(c.receive_native_data(head).status==Status::conflict && !c.fragment_pending() && c.native_receive_floor()==prior+2,679);
            CHECK(c.receive_native_data(tail).status==Status::conflict,680);
        }
        CHECK(!f.root.intent()->requested_on,681);
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),682);
    }
    // EV107B: native capture and legacy stamped command APIs must never
    // cross over during the immutable startup owner's lifetime.
    for (unsigned mode=0;mode<3;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),683);
        auto encoded=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(encoded.ok() && f.access.create(f.request(0),*encoded.get()).ok(),684);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,685);
        const auto stamp=f.root.intent()->stamp;
        const auto topic=light.get()->view();
        const auto n=static_cast<int>(on_bytes.size());
        const auto t=static_cast<int>(topic.size());
        NativeMqttData head{10,42,1,{topic.data(),topic.size()},{on_bytes.data(),3},t,3,n,0,false};
        NativeMqttData tail{10,42,1,{}, {on_bytes.data()+3,on_bytes.size()-3},0,n-3,n,3,false};
        if (mode==0) {
            CHECK(c.receive_native_data(head).status==ok && c.fragment_pending() && c.native_receive_floor()==1,686);
            CHECK(c.push_at_arrival(10,1,topic,false,on_bytes.size(),3,on_bytes.substr(3),stamp).status==Status::conflict &&
                c.fragment_pending() && c.native_receive_floor()==1,687);
            CHECK(c.push_native_data_at_arrival(10,1,nullptr,0,false,n,3,on_bytes.data()+3,n-3,stamp).status==Status::conflict &&
                c.fragment_pending(),688);
            CHECK(c.receive_native_data(tail).complete,689);
            CHECK(c.push_at_arrival(11,1,topic,false,on_bytes.size(),3,on_bytes.substr(3),stamp).status==Status::unauthorized &&
                c.native_receive_floor()==1,697);
        } else {
            if (mode==1)
                CHECK(c.push_at_arrival(10,1,topic,false,on_bytes.size(),0,on_bytes.substr(0,3),stamp).status==ok,690);
            else
                CHECK(c.push_native_data_at_arrival(10,1,topic.data(),t,false,n,0,on_bytes.data(),3,stamp).status==ok,691);
            CHECK(c.fragment_pending() && c.native_receive_floor()==1,692);
            CHECK(c.push_at_arrival(11,1,topic,false,on_bytes.size(),3,on_bytes.substr(3),stamp).status==Status::unauthorized &&
                c.fragment_pending() && c.native_receive_floor()==1,698);
            CHECK(c.receive_native_data(tail).status==Status::conflict &&
                c.receive_native_data(head).status==Status::conflict &&
                c.fragment_pending() && c.native_receive_floor()==1,693);
            const auto done=mode==1
                ?c.push_at_arrival(10,1,topic,false,on_bytes.size(),3,on_bytes.substr(3),stamp)
                :c.push_native_data_at_arrival(10,1,nullptr,0,false,n,3,on_bytes.data()+3,n-3,stamp);
            CHECK(done.status==ok && done.complete && !c.fragment_pending(),694);
        }
        CHECK(!f.root.intent()->requested_on && f.root.dispatch()==ok &&
            f.root.commit_scene(80)==ok && f.root.intent()->requested_on,695);
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),696);
    }
    // EV108: complete native HA birth shares the single command receive floor,
    // immutable route, session and existing EV104 publication hint owner.
    // Authored real RuntimeRoot test; requires complete host checkout to run.
    for (unsigned mode=0;mode<11;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),700);
        auto preset_image=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(preset_image.ok() && f.access.create(f.request(0),*preset_image.get()).ok(),701);
        auto request=f.request(0);request.peer.transport=ha;
        StartupRootGate gate{f};StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,request,topics,100000,{20,100}};
        std::array<char,1200> scratch{};
        auto exact=topics.topic(TopicRole::birth);CHECK(exact.ok(),702);
        const auto birth_topic=exact.get()->view();
        constexpr std::string_view online="online";
        NativeMqttData birth{10,42,1,{birth_topic.data(),birth_topic.size()},
            {online.data(),online.size()},static_cast<int>(birth_topic.size()),6,6,0,true};
        if (mode==0) {
            CHECK(c.receive_native_birth(birth)==Status::unauthorized && c.native_receive_floor()==1,703);
        }
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,704);
        const auto before=c.native_receive_floor();
        if (mode==2) {
            birth.session=11;
            CHECK(c.receive_native_birth(birth)==Status::unauthorized && c.native_receive_floor()==before,705);
            birth.session=10;
        } else if (mode==3) {
            birth.total=7;
            CHECK(c.receive_native_birth(birth)==Status::invalid && c.native_receive_floor()==before+1,706);
            birth.total=6;
        } else if (mode==4) {
            birth.topic=birth.topic.first(2);
            CHECK(c.receive_native_birth(birth)==Status::invalid && c.native_receive_floor()==before+1,707);
            birth.topic={birth_topic.data(),birth_topic.size()};
        } else if (mode==5) {
            CHECK(c.birth_at_arrival(10,1,birth_topic,online)==ok && c.native_receive_floor()==1,708);
            CHECK(c.receive_native_birth(birth)==Status::conflict && c.native_receive_floor()==1,709);
        } else if (mode==8) {
            gate.birth_scope=false;
            CHECK(c.receive_native_birth(birth)==Status::unauthorized && c.native_receive_floor()==before+1,710);
            gate.birth_scope=true;
        } else if (mode==9) {
            constexpr std::string_view not_online="onlinx";
            birth.data={not_online.data(),not_online.size()};
            CHECK(c.receive_native_birth(birth)==Status::invalid && c.native_receive_floor()==before+1,711);
            birth.data={online.data(),online.size()};
        } else if (mode==10) {
            birth.qos=0;birth.packet_id=0;birth.retained=false;
        }
        if (mode==5) {
            CHECK(!f.root.intent()->requested_on,712);
        } else if (mode==7) {
            const auto command=preset.get()->view();
            NativeMqttData first{10,73,1,{command.data(),command.size()},
                {preset_bytes.data(),3},static_cast<int>(command.size()),3,
                static_cast<int>(preset_bytes.size()),0,false};
            NativeMqttData final{10,73,1,{},{preset_bytes.data()+3,preset_bytes.size()-3},
                0,static_cast<int>(preset_bytes.size()-3),static_cast<int>(preset_bytes.size()),3,false};
            CHECK(c.receive_native_data(first).status==ok && c.fragment_pending() &&
                c.native_receive_floor()==1,713);
            CHECK(c.receive_native_birth(birth)==Status::busy && c.fragment_pending() &&
                c.native_receive_floor()==1,714);
            CHECK(c.receive_native_data(final).complete && !c.fragment_pending(),715);
            CHECK(c.receive_native_birth(birth)==ok && c.native_receive_floor()==2,716);
            CHECK(!f.root.intent()->requested_on && f.root.dispatch()==ok &&
                f.root.commit_scene(0)==ok,717);
        } else {
            // An invalid or denied birth attempt consumes its own receive
            // ordinal. Check this accepted retry against the *live* floor,
            // never the pre-rejection value captured above.
            const auto retry_before=c.native_receive_floor();
            CHECK(c.receive_native_birth(birth)==ok &&
                c.native_receive_floor()==retry_before+1,718);
            if (mode==6) {
                CHECK(c.birth_at_arrival(10,before+2,birth_topic,online)==Status::conflict &&
                    c.native_receive_floor()==before+1,719);
            }
            if (mode==1) {
                const auto command=preset.get()->view();
                NativeMqttData first{10,73,1,{command.data(),command.size()},
                    {preset_bytes.data(),3},static_cast<int>(command.size()),3,
                    static_cast<int>(preset_bytes.size()),0,false};
                NativeMqttData final{10,73,1,{},{preset_bytes.data()+3,preset_bytes.size()-3},
                    0,static_cast<int>(preset_bytes.size()-3),static_cast<int>(preset_bytes.size()),3,false};
                CHECK(c.receive_native_data(first).status==ok && c.fragment_pending() &&
                    c.native_receive_floor()==before+2,720);
                CHECK(c.receive_native_data(final).complete && !c.fragment_pending(),721);
                CHECK(f.root.dispatch()==ok && f.root.commit_scene(0)==ok &&
                    f.root.reported_selection(request.catalog.epoch,request.catalog.generation).id==1,722);
            }
        }
        CHECK(!f.root.intent()->requested_on,723);
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),724);
    }
    // EV109: actual owner-local retirement/wrong session/late callback proof.
    // Transport quiescence is still a separate native gate fact, not modeled
    // as a side effect of this local close. Root tests NOT RUN until checkout.
    for (unsigned mode=0;mode<6;++mode) {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),725);
        auto image=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
        CHECK(image.ok() && f.access.create(f.request(0),*image.get()).ok(),726);
        auto req=f.request(0);req.peer.transport=ha;StartupRootGate gate{f};
        StartupRootPort port;
        StartupRootCommands c{f.root,f.access,gate,req,topics,100000,{20,100}};
        std::array<char,1200> scratch{};
        CHECK(drive(c,port,scratch) && c.ack(port.ticket,9)==ok,727);
        CHECK(!c.native_callbacks_retired() && c.native_receive_floor()==0,728);
        const auto topic=preset.get()->view();
        const int n=static_cast<int>(preset_bytes.size());
        NativeMqttData first{10,42,1,{topic.data(),topic.size()},
            {preset_bytes.data(),3},static_cast<int>(topic.size()),3,n,0,false};
        NativeMqttData tail{10,42,1,{},{preset_bytes.data()+3,preset_bytes.size()-3},
            0,n-3,n,3,false};
        if (mode==0) {
            CHECK(c.receive_native_data(first).status==ok && c.fragment_pending() &&
                c.native_receive_floor()==1,729);
            CHECK(c.retire_native_callbacks(11)==Status::unauthorized && c.fragment_pending() &&
                !c.native_callbacks_retired() && c.native_receive_floor()==1,730);
        } else if (mode==1) {
            CHECK(c.retire_native_callbacks(0)==Status::unauthorized &&
                !c.native_callbacks_retired() && c.native_receive_floor()==0,731);
        } else if (mode==2) {
            CHECK(c.push_at_arrival(10,1,topic,false,preset_bytes.size(),0,
                preset_bytes.substr(0,3),f.root.intent()->stamp).status==ok &&
                c.fragment_pending() && c.native_receive_floor()==1,732);
        } else if (mode==3) {
            auto exact=topics.topic(TopicRole::birth);CHECK(exact.ok(),733);
            const auto birth_topic=exact.get()->view();
            constexpr std::string_view online="online";
            NativeMqttData birth{10,57,1,{birth_topic.data(),birth_topic.size()},
                {online.data(),online.size()},static_cast<int>(birth_topic.size()),6,6,0,true};
            CHECK(c.receive_native_birth(birth)==ok && c.native_receive_floor()==1,734);
        }
        if (mode==5) {
            gate.live=false;
            const auto probe=c.service();(void)probe;
            CHECK(c.native_callbacks_retired() && c.phase()==BootstrapPhase::close_required,743);
        }
        if (mode==4 || mode==5) {
            if (mode==4) c.disconnect();
            CHECK(c.native_callbacks_retired() && c.retire_native_callbacks(10)==Status::conflict,735);
        } else {
            const auto before=c.native_receive_floor();
            CHECK(c.retire_native_callbacks(10)==ok && c.native_callbacks_retired() &&
                !c.fragment_pending() && c.native_receive_floor()==before,736);
            CHECK(c.retire_native_callbacks(10)==Status::conflict,737);
        }
        const auto readback=c.native_receive_floor();
        CHECK(c.receive_native_data(first).status==Status::conflict &&
            c.receive_native_data(tail).status==Status::conflict &&
            c.native_receive_floor()==readback,738);
        CHECK(c.receive_native_birth({10,88,1,{}, {},0,0,6,0,true})==Status::conflict &&
            c.native_receive_floor()==readback,739);
        CHECK(c.confirm_closed(11)==Status::conflict && c.confirm_closed(10)==Status::busy,740);
        CHECK(!f.root.intent()->requested_on,742);
        gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),741);
    }
    std::printf("actual Root startup/shared fragment integration; owner=%zu bytes (host only)\n",sizeof(StartupRootCommands));
    return 0;
}
