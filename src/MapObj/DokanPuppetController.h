#pragma once

#include <basis/seadTypes.h>

#include "Library/Nerve/NerveStateBase.h"

namespace al {
class HitSensor;
class LiveActor;
}  // namespace al

class Dokan;
struct DokanInfo;
class IUsePlayerPuppet;

class DokanPuppetController : public al::NerveStateBase {
public:
    DokanPuppetController(al::LiveActor*);

    bool judgeMsgBindStart(al::HitSensor*, al::HitSensor*, const al::LiveActor*, const DokanInfo*);
    void startBind(al::HitSensor* other, al::HitSensor* self, const al::LiveActor* originDokan, const al::LiveActor* destinationDokan,
                   const DokanInfo* originInfo, const DokanInfo* destinationInfo, bool, bool);
    void warp();
    void calcMoveMtxUp();
    void calcMoveMtxSide();
    void calcMoveMtxUpsideDown();
    void out();
    void cancelBind();

    void exeWait();
    void exeMoveIn();
    void exeIn();
    void exeDirectIn();
    void exeOut();
    void exeOnlyWarp();

    IUsePlayerPuppet* getPlayerPuppet() const { return mPlayerPuppet; }

private:
    IUsePlayerPuppet* mPlayerPuppet;
    Dokan* mOriginDokan;
    Dokan* mDestinationDokan;
    DokanInfo* mOriginInfo;
    DokanInfo* mDestinationInfo;
    char filler[0x68];
};

static_assert(sizeof(DokanPuppetController) == 0xa8);
