#pragma once
#include <mkw/math.hpp>
#include <algorithm>
#include <cmath>

namespace mkw {
struct DriverFootHit {Vec3 push{},normal{};bool hit=false;};
struct DriverFootNoise {float force=0,angle=0;unsigned delay=0;};
DriverFootHit queryDriverFoot(float radius,Vec3 position,Vec3 previous);
DriverFootNoise sampleDriverFootNoise();

// USA807c86ac..807c89d8 and 807c8d74..807c8f28. Contact is sampled on
// simulation ticks. Pose evaluation only reads the completed offsets.
class DriverFootContact {
public:
    void reset(){offset_={};velocity_={};accumulated_={};lean_=angle_=0;delay_=0;}
    bool active(unsigned side)const{
        return dot(offset_,offset_)>=(side==0?.01f:10000.f)||lean_*lean_>=.01f;
    }
    Vec3 rootStep(Vec3 forward,float scale){
        accumulated_=accumulated_*.9f+offset_*(.06f/scale);
        lean_+=(.5f*dot(offset_,forward)/scale-lean_)*.13f;
        return accumulated_+forward*lean_;
    }
    float rootTurn(float scale)const{return .15f*accumulated_.y/scale;}
    bool needsImpulse(bool planting,const DriverFootHit& contact){
        if(!planting||!contact.hit)return false;
        return --delay_<0;
    }
    void step(bool planting,const DriverFootHit& contact,float scale,bool reduced,
            bool impulse,DriverFootNoise noise){
        if(planting){
            if(contact.hit){
                offset_+=(contact.push-offset_)*.2f;
                if(impulse){
                    const float scaled=noise.force*(scale>1?1+.5f*(scale-1):scale);
                    velocity_=contact.normal*(scaled*(reduced?.5f:1.f));
                    angle_=noise.angle*(reduced?.5f:1.f)+.03f;
                    delay_=int(noise.delay)+6;
                }
                velocity_=velocity_*.7f;offset_+=velocity_;
            }else offset_=offset_*.8f;
        }else offset_=offset_*.8f;
    }
    Vec3 offset()const{return offset_;}
    float pitch(float scale)const{
        const float t=offset_.y/scale*.125f;
        return angle_*(.20000004768371582f+.7999999523162842f*t)*t;
    }
private:
    Vec3 offset_{},velocity_{},accumulated_{};
    float lean_=0,angle_=0;
    int delay_=0;
};
}
