#pragma once

// Actual RuntimeRoot, RuntimeControl, PresetCatalogAccess and bounded startup
// + shared fragment composition. Native transport, clock and medium fixtures
// do not certify TLS, durable storage, broker ACKs or optical state.
#include "mqtt_startup_commands.hpp"

struct StartupRootGate {
    RefFixture& f;
    bool live{true},scope{true},quiescent{};
    luma::network::PublicationTicket retired_ticket{};
    std::uint16_t retired_packet{};
    std::string_view retired_topic{};
    unsigned retire_checks{};
    bool expire_on_retire{},revoke_on_retire{};
    bool retired_publication(luma::network::PublicationTicket t,std::uint16_t packet,std::string_view topic) noexcept {
        ++retire_checks;
        if (expire_on_retire) f.b.now=20;
        if (revoke_on_retire) live=false;
        return t==retired_ticket && packet==retired_packet && topic==retired_topic;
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
    bool permits_ingress(std::uint64_t session,luma::network::TopicRole,std::string_view) const noexcept {return scope && session==10;}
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
    // Exact native retirement is a fixture contract, not broker evidence.
    for (unsigned mode=0;mode<15;++mode) {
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
        if (mode>=13) {
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,523);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,on},1).status==ok,524);
            CHECK(f.root.dispatch()==ok && f.root.commit_scene(80)==ok,525);
        } else CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,526);
        CHECK(c.refresh_states(1)==ok && c.phase()==BootstrapPhase::light_state,527);
        if (mode==1) CHECK(pub() && c.phase()==BootstrapPhase::preset_state,528);
        CHECK(c.stage(scratch)==ok && c.send(port)==ok,529);
        const auto old=port.ticket;
        auto role=MqttTopics::publication_role(port.kind);CHECK(role.ok(),530);
        auto name=topics.topic(*role.get());CHECK(name.ok(),531);
        gate.retired_ticket=old;gate.retired_packet=9;gate.retired_topic=name.get()->view();
        if (mode>=13) {
            auto ep=f.root.endpoint({rest,1,10});CHECK(ep,532);
            CHECK(ep->submit({{rest,1,10},CommandOperation::light,f.root.epoch(),req.expires_us,f.root.intent()->stamp.revision,off},2).status==ok,533);
            if (mode==13) CHECK(f.root.step()==ok && f.finish(),534);
        } else if (mode!=8) CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,535);
        if (mode==2) gate.retired_ticket={};
        if (mode==3) gate.retired_packet=8;
        if (mode==4) f.b.now=20;
        if (mode==5) gate.scope=false;
        if (mode==6) CHECK(f.access.create(f.request(0),*p.get()).ok(),536);
        if (mode==9) gate.retired_topic="wrong";
        if (mode==10) gate.expire_on_retire=true;
        if (mode==11) gate.revoke_on_retire=true;
        // Wrong ACKs are inert even when a higher arrival floor is supplied.
        CHECK(c.repair_ack({old.session,old.sequence+1},9,99)==Status::conflict && gate.retire_checks==0,537);
        CHECK(c.repair_ack(old,8,99)==Status::conflict && gate.retire_checks==0,538);
        const auto sends=port.sends;
        const auto status=c.repair_ack(old,9,mode==7?0:2);
        if (mode==0 || mode==1 || mode==12 || mode==13) {
            CHECK(status==ok && c.phase()==BootstrapPhase::offline && port.sends==sends && gate.retire_checks==1,539);
            CHECK(push(3).status==Status::unauthorized && c.resume(3)==Status::conflict,540);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="offline" && port.ticket.sequence==old.sequence+1,541);
            CHECK(c.ack(old,9)==Status::conflict && c.phase()==BootstrapPhase::offline,542);
            CHECK(c.ack(port.ticket,9)==ok && c.bind()==ok && pub() && pub(),543);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload().find("\"state\":\"OFF\"")!=std::string_view::npos && c.ack(port.ticket,9)==ok,544);
            CHECK(c.stage(scratch)==ok && c.send(port)==ok && port.payload()=="Manual" && c.ack(port.ticket,9)==ok && pub(),545);
            CHECK(c.phase()==BootstrapPhase::ready && push(3).status==Status::unauthorized && c.resume(3)==ok,546);
            CHECK(push(3).status==Status::conflict && !f.root.intent()->requested_on && port.subs==3,547);
            if (mode==12) {
                CHECK(f.select(1,2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,548);
                CHECK(c.refresh_states(3)==ok && c.stage(scratch)==ok && c.send(port)==ok,549);
                CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,550);
                gate.retired_ticket=port.ticket;
                CHECK(c.repair_ack(port.ticket,9,4)==Status::conflict && c.phase()==BootstrapPhase::close_required,551);
            }
        } else {
            CHECK(status==(mode==4 || mode==10?Status::timeout:mode==5 || mode==11?Status::unauthorized:mode==14?Status::busy:Status::conflict),552);
            CHECK(c.phase()==BootstrapPhase::close_required && port.sends==sends && push(3).status==Status::unauthorized,553);
            if (mode==14) CHECK(f.root.step()==ok && f.finish(),554);
        }
        c.disconnect();gate.quiescent=true;CHECK(c.confirm_closed(10)==ok && f.retire(),555);
    }
    std::printf("actual Root startup/shared fragment integration; owner=%zu bytes (host only)\n",sizeof(StartupRootCommands));
    return 0;
}
