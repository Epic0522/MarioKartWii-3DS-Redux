#pragma once
#include <mkw/math.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mkw {
// Driver model callbacks, USA807c70d8..807c7b58. The authored elbow/knee
// supplies the bend plane. Transport that plane with the endpoint direction
// before solving the two original segment lengths.
struct DriverLimbSolution {
    Vec3 middle{};
    float stretch=1;
    bool valid=false;
};

inline Vec3 transportDriverLimbVector(Vec3 from,Vec3 to,Vec3 value){
    // USA807ce5ac. At an exactly reversed axis the source divides by zero.
    // Retain a proper half-turn for this degenerate 3DS palette input.
    constexpr float cutoff=-1.f;
    const float cosine=dot(from,to);
    if(cosine<=cutoff){
        const Vec3 axis=normalized(cross(from,{0,1,0}),normalized(cross(from,{1,0,0}),{0,0,1}));
        return axis*(2*dot(axis,value))-value;
    }
    const Vec3 axis=cross(from,to);
    return value*cosine+cross(axis,value)+axis*(dot(axis,value)/(1+cosine));
}

inline DriverLimbSolution solveDriverLimb(Vec3 root,Vec3 middle,Vec3 end,
        Vec3 target,Vec3 bendAxis){
    DriverLimbSolution result;
    const Vec3 original=end-root,desired=target-root;
    const float upperSquared=dot(middle-root,middle-root);
    const float lowerSquared=dot(end-middle,end-middle);
    const float originalSquared=dot(original,original),desiredSquared=dot(desired,desired);
    if(!std::isfinite(upperSquared+lowerSquared+originalSquared+desiredSquared)||
            std::min({upperSquared,lowerSquared,originalSquared,desiredSquared})<1.e-10f)return result;
    const float upper=std::sqrt(upperSquared),lower=std::sqrt(lowerSquared);
    const float originalLength=std::sqrt(originalSquared),desiredLength=std::sqrt(desiredSquared);
    const float reach=upper+lower;
    // USA807c76d8..807c7714. Stretch begins when the endpoint exceeds its
    // authored reach, including the source 0.1 transition around full reach.
    if(desiredLength>originalLength){
        const float length=desiredLength>reach?
            desiredLength+.1f*(reach-originalLength):reach+.1f*(desiredLength-originalLength);
        result.stretch=length/reach;
    }
    const Vec3 from=original*(1/originalLength),to=desired*(1/desiredLength);
    const float stretchSquared=result.stretch*result.stretch;
    const float projection=.5f*(1+(upperSquared-lowerSquared)*stretchSquared/desiredSquared);
    const float height=std::sqrt(std::max(0.f,upperSquared*stretchSquared-desiredSquared*projection*projection));
    if(height==0){result.middle=root+desired*projection;result.valid=true;return result;}
    const Vec3 pole=transportDriverLimbVector(from,to,bendAxis);
    Vec3 bend=transportDriverLimbVector(from,to,middle-root);
    bend=normalized(bend,pole);
    // The native reach ratio blends the authored bend toward the bone's Y.
    bend=pole+(bend-pole)*std::min(desiredLength/reach,1.f);
    bend=bend-to*dot(bend,to);
    const float bendSquared=dot(bend,bend);
    if(!std::isfinite(bendSquared)||bendSquared<1.e-10f)return result;
    bend=bend*(1/std::sqrt(bendSquared));
    result.middle=root+desired*projection+bend*height;
    result.valid=std::isfinite(result.middle.x+result.middle.y+result.middle.z);
    return result;
}

// The cooker retains GX palette indices and the nearest limb ancestor of
// each matrix. 255 denotes geometry outside these four chains.
struct DriverLimbBinding {
    std::array<uint8_t,12> joints{}; // left hand, right hand, left foot, right foot
    std::array<uint8_t,128> owners{};
    bool hands=false,feet=false;
    uint8_t character=0,vehicle=0;
};

// USA808a1bb8 and 807c4728. Bits 0..3 keep hands/feet on the
// vehicle, bits 4..5 request road contact, bit 6 classifies authored clips.
inline uint8_t originalDriverLimbFlags(unsigned state,unsigned character,unsigned vehicle){
    constexpr uint8_t flags[]={15,15,83,99,15,15,64,15,64,64,64,0,0,0,0,0,0,0,0,0,
        64,64,64,64,64,64,64,15,15,15,15,0,0,0,0,0,0,0,0,0,67};
    uint8_t result=state<std::size(flags)?flags[state]:0;
    if(vehicle>=18){
        constexpr unsigned light[]={1,4,5,6,8,12,13,14,24,25,26,27,28,29,43};
        if(std::find(std::begin(light),std::end(light),character)!=std::end(light))result&=~12u;
        const bool marioLuigi=character==0||character==7;
        if(result&16){result&=~16u;if(!marioLuigi)result|=4;}
        if(result&32){result&=~32u;if(!marioLuigi)result|=8;}
        if(marioLuigi)result&=~48u;
    }
    if(character==19&&(state==2||state==3||state==7||state==40))result&=~3u;
    if((state==21||state==22)&&vehicle>=19&&vehicle<=35){
        constexpr uint8_t type[]={2,0,0,3,0,0,2,1,0,2,1,0,3,0,0,3,1};
        const unsigned rule=type[vehicle-19];
        if((rule==1&&character==2)||(rule==2&&(character==20||character==18))||
                (rule==3&&(character==0||character==7||character==18)))result|=1;
    }
    return result;
}

class DriverLimbWeights {
public:
    void reset(){weights_={};valid_=false;}
    bool step(unsigned tick,uint8_t current,uint8_t previous,bool transitioning){
        if(valid_&&tick==tick_)return false;
        const auto old=weights_;
        if(valid_&&tick<tick_)weights_={};
        valid_=true;tick_=tick;
        for(unsigned i=0;i<weights_.size();++i){
            const bool anchored=(current&(1u<<i))&&(!transitioning||(previous&(1u<<i)));
            weights_[i]=std::clamp(weights_[i]+(anchored?.1f:-.15f),0.f,1.f);
        }
        return old!=weights_;
    }
    float operator[](unsigned i)const{return weights_[i];}
private:
    std::array<float,4> weights_{};
    unsigned tick_=0;
    bool valid_=false;
};
}
