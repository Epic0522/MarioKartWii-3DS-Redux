#include <mkw/driver_foot.hpp>
#include <game/field/CollisionDirector.hh>
#include <game/system/RaceManager.hh>

namespace mkw {
DriverFootHit queryDriverFoot(float radius,Vec3 position,Vec3 previous){
    DriverFootHit result;
    auto* collision=Kinoko::Field::CollisionDirector::Instance();
    if(!collision||radius<=0)return result;
    Kinoko::EGG::Vector3f push,normal;
    result.hit=collision->checkDriverFootSphere(radius,{position.x,position.y,position.z},
        {previous.x,previous.y,previous.z},push,normal);
    if(result.hit){result.push={push.x,push.y,push.z};result.normal={normal.x,normal.y,normal.z};}
    return result;
}
DriverFootNoise sampleDriverFootNoise(){
    auto* race=Kinoko::System::RaceManager::Instance();
    if(!race)return {};
    auto& random=race->random();
    return {3.f+random.getF32(5.f),random.getF32(.07f),random.getU32(8)};
}
}
