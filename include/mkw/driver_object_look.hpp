#pragma once
#include <mkw/driver_controller.hpp>
#include <mkw/race_items.hpp>
#include <mkw/race_hud.hpp>
#include <mkw/item_rules.hpp>
#include <game/field/ObjectDirector.hh>
#include <array>
#include <algorithm>
#include <limits>
namespace mkw {
// DriverMgr80784820/849dc/84c60: source actor requests, live target,
// per-racer quiet interval, duration, exclusion and three-dimensional range.
class DriverObjectLook {
public:
    void step(unsigned tick,Vec3 racer,std::span<const Kinoko::Field::ObjectBase::DriverLookCue> cues,
            std::span<Kinoko::Field::ObjectBase* const> objects,unsigned player){
        if(valid_&&tick==tick_)return;
        if(!valid_||tick<tick_)reset();
        valid_=true;tick_=tick;appliedOwnCloud_=false;player_=player;
        if(live_&&target_&&std::find(objects.begin(),objects.end(),target_)==objects.end()){
            target_=nullptr;remaining_=0;live_=false;
        }
        if(remaining_){--remaining_;quiet_=0;}
        else{target_=nullptr;quiet_=std::min(quiet_+1,1000000u);}
        for(const auto& cue:cues){
            if(!cue.object||player==cue.exclude||(cue.player<12&&cue.player!=player)||quiet_<cue.cooldown)continue;
            auto p=cue.object->pos()+cue.centerOffset;
            const Vec3 center{p.x,p.y,p.z};
            if(cue.player>=12&&dot(center-racer,center-racer)>=cue.radius*cue.radius)continue;
            target_=cue.object;remaining_=cue.duration;live_=cue.player<12;activeCloud_=12;
            const auto& target=cue.object->pos();point_={target.x,target.y,target.z};
        }
    }
    bool requestPoint(Vec3 point,unsigned duration,unsigned cooldown){
        if(quiet_<cooldown||!duration)return false;
        target_=nullptr;point_=point;live_=false;remaining_=duration;activeCloud_=12;
        return true;
    }
    void itemRequests(const RaceItems& items,const RaceHud* hud,unsigned player,Vec3 position){
        const auto racers=items.racers();
        // ItemObjBanana8079b79c: one nearest-racer request on update10.
        for(const auto& actor:items.actors()){
            if(!actor.active||actor.explosion||actor.kind!=ItemKind::Banana||actor.age!=10)continue;
            unsigned nearest=12;
            float distance=5000.f*5000.f;
            for(unsigned i=0;i<racers.size();++i){
                const Vec3 delta=racers[i].position-actor.position;
                const float square=dot(delta,delta);
                if(square<distance){nearest=i;distance=square;}
            }
            if(nearest==player)requestPoint(actor.position,40,10);
        }
        if(!hud)return;
        if(remaining_&&activeCloud_<12){
            if(!items.hud(activeCloud_).cloud){
                for(unsigned i=0;i<racers.size();++i)
                    if(items.hud(i).cloud&&items.hud(i).cloudFrom==activeCloud_){activeCloud_=i;break;}
            }
            Vec3 live;
            if(hud->cloudPosition(activeCloud_,live))point_=live;
        }
        for(unsigned carrier=0;carrier<racers.size();++carrier){
            const unsigned remaining=items.hud(carrier).cloud;
            Vec3 cloud;
            if(!remaining||!hud->cloudPosition(carrier,cloud))continue;
            // ItemObjKumo807d7fcc uses the same world position as its model.
            const Vec3 delta=position-cloud;
            if(carrier!=player&&dot(delta,delta)<900.f*900.f)requestPoint(cloud,90,90);
            if(carrier!=player)continue;
            const unsigned age=CloudDuration-std::min<unsigned>(CloudDuration,remaining);
            const unsigned phase=age>=480?2:age>=240?1:0;
            if(age<cloudAge_||phase!=cloudPhase_){
                cloudSeen_=false;cloudDuration_=phase==2?120u:phase==1?80u:60u;
            }
            if(items.hud(carrier).cloudFrom<12){cloudSeen_=false;cloudDuration_=80;}
            cloudAge_=age;cloudPhase_=phase;
            if(!cloudSeen_&&requestPoint(cloud,std::min(remaining,cloudDuration_),15)){
                activeCloud_=carrier;
            }
        }
        if(!items.hud(player).cloud){cloudSeen_=false;cloudAge_=cloudPhase_=0;cloudDuration_=60;}
    }
    void apply(DriverSignals& signals){
        if(!remaining_||signals.hasLookTarget)return;
        appliedOwnCloud_=activeCloud_==player_;
        signals.hasLookTarget=true;signals.lookTarget=point_;
        if(live_){const auto& p=target_->pos();signals.lookTarget={p.x,p.y,p.z};}
        signals.lookResponse=.7f;
    }
    void acknowledge(bool allowed){if(appliedOwnCloud_&&allowed)cloudSeen_=true;}
    void reset(){target_=nullptr;remaining_=quiet_=tick_=0;valid_=false;cloudSeen_=false;cloudAge_=cloudPhase_=0;activeCloud_=12;cloudDuration_=60;}
    bool active()const{return remaining_!=0;}
private:
    const Kinoko::Field::ObjectBase* target_=nullptr;
    Vec3 point_{};
    unsigned cloudAge_=0,cloudPhase_=0,activeCloud_=12,cloudDuration_=60;
    bool cloudSeen_=false,appliedOwnCloud_=false;
    unsigned player_=12;
    unsigned remaining_=0,quiet_=0,tick_=0;bool valid_=false,live_=false;
};
struct DriverObjectLookState {
    std::array<DriverObjectLook,12> looks;
    std::array<unsigned,12> generation{};
};
inline DriverObjectLookState& driverObjectLookState(){
    static DriverObjectLookState state;
    return state;
}
inline void driverObjectLookAcknowledge(unsigned player,bool allowed){
    auto& state=driverObjectLookState();
    if(player<state.looks.size())state.looks[player].acknowledge(allowed);
}
inline void driverObjectSignals(DriverSignals& signals,unsigned player,Vec3 position,
        const RaceItems* items=nullptr,const RaceHud* hud=nullptr){
    auto& state=driverObjectLookState();
    auto& looks=state.looks;
    auto& generation=state.generation;
    if(player>=looks.size())return;
    auto* director=Kinoko::Field::ObjectDirector::Instance();
    if(!director){looks[player].reset();return;}
    if(generation[player]!=director->driverLookGeneration()){
        looks[player].reset();generation[player]=director->driverLookGeneration();
    }
    const auto& objects=director->objects();
    looks[player].step(director->sceneFrame(),position,director->driverLooks(),
        std::span<Kinoko::Field::ObjectBase* const>(objects.begin(),objects.size()),player);
    if(items)looks[player].itemRequests(*items,hud,player,position);
    looks[player].apply(signals);
}
}
