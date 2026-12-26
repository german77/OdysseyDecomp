#pragma once

#include <basis/seadTypes.h>
#include <math/seadVector.h>

#include "Library/LiveActor/LiveActor.h"

namespace al {
struct ActorInitInfo;
class HitSensor;
class BreakModel;
class CollisionPartsConnector;
}  // namespace al

class KoopaPuppet;

class DokanKoopa : public al::LiveActor {
public:
    DokanKoopa(const char*);
    void init(const al::ActorInitInfo&);
    void initAfterPlacement();
    void control();
    void attackSensor(al::HitSensor*, al::HitSensor*);

    void exeWait();
    void exeInStart();
    void exeIn();
    void exeInWait();
    void exeOutSign();
    void exeOut();

private:
    DokanKoopa* mExit;
    al::BreakModel* mDokan2DBreak;
    KoopaPuppet* mPuppet;
    sead::Vecto3f mPuppetTrans;
    sead::Quatf mPuppetQuat;
    al::CollisionPartsConnector* mPartsConnector;
};

static_assert(sizeof(DokanKoopa) == 0x148);
