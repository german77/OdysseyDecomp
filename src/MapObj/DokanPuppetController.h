#pragma once

#include <basis/seadTypes.h>
#include <math/seadMatrix.h>

#include "Library/Nerve/NerveStateBase.h"

namespace al {
class HitSensor;
class LiveActor;
}  // namespace al

struct DokanInfo;
class IUsePlayerPuppet;

class DokanPuppetController : public al::NerveStateBase {
public:
    DokanPuppetController(al::LiveActor*);

    bool judgeMsgBindStart(al::HitSensor* other, al::HitSensor* self, const al::LiveActor* dokan, const DokanInfo* info);
    void startBind(al::HitSensor* other, al::HitSensor* self, const al::LiveActor* originDokan,
                   const al::LiveActor* destinationDokan, const DokanInfo* originInfo,
                   const DokanInfo* destinationInfo, bool, bool);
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

    bool get_a0() const { return _a0; }

    bool get_a1() const { return _a1; }

private:
    void updatePuppetAction_();

    IUsePlayerPuppet* mPlayerPuppet = nullptr;
    const al::LiveActor* mOriginDokan = nullptr;
    const al::LiveActor* mDestinationDokan = nullptr;
    const DokanInfo* mOriginInfo = nullptr;
    const DokanInfo* mDestinationInfo = nullptr;
    sead::Matrix34f mtx2;
    sead::Matrix34f mtx;
    bool _a0 = false;
    bool _a1 = false;
    bool mIsDirect = false;
    bool _a3 = false;
    bool mIsHome = false;
};

static_assert(sizeof(DokanPuppetController) == 0xa8);
