#pragma once

#include <basis/seadTypes.h>
#include <math/seadVector.h>

#include "Library/LiveActor/LiveActor.h"
#include "Util/IUseDimension.h"

namespace al {
struct ActorInitInfo;
class SensorMsg;
class HitSensor;
class MtxConnector;
class CollisionObj;
class CameraTicket;
class KeyMoveCameraObj;
}  // namespace al

class ActorDimensionKeeper;
class DokanPuppetController;
struct DokanInfo;

class DokanMaze : public al::LiveActor, public IUseDimension {
public:
    DokanMaze(const char*);

    void init(const al::ActorInitInfo& info) override;
    void initAfterPlacement() override;
    void appear() override;
    void kill() override;
    void control() override;
    void endClipped() override;
    void attackSensor(al::HitSensor* self, al::HitSensor* other) override;
    bool receiveMsg(const al::SensorMsg* message, al::HitSensor* other,
                    al::HitSensor* self) override;
    void startAppear();
    void startDisappear();
    void tryStartObjectCamera();
    void tryEndObjectCamera();
    bool tryStartKeyMoveCamera();
    bool isEndKeyMoveCamera() const;
    bool isAppearStart();
    void setIsExitOnly();

    void exeWait();
    void exeReadyBind();
    void exeIn();
    void exeWaitCameraInterpolate();
    void exeWaitCameraKeyMove();
    void exeWaitAppear();
    void exeOut();
    void exeWaitDisappear();
    void exeAppear();
    void exeDisappear();

    ActorDimensionKeeper* getActorDimensionKeeper() const override { return mDimensionKeeper; }

    void setDestinationDokan(DokanMaze* dstDokan) { mDestinationDokan = dstDokan; }

    DokanInfo* getInfo() const { return mInfo; }

    bool isUseStartCamera() const { return mIsUseStartCamera; }

    bool get164() const { return mIs164; }

    void set165(bool value) { mIs165 = value; }

    al::KeyMoveCameraObj* getKeyMoveCamera() const {
        if (mKeyMoveCameraObj)
            return mKeyMoveCameraObj;
        if (mDestinationDokan)
            return mDestinationDokan->mKeyMoveCameraObj;
        return nullptr;
    }

private:
    DokanMaze* mDestinationDokan = nullptr;
    DokanInfo* mInfo = nullptr;
    DokanPuppetController* mPuppetController = nullptr;
    ActorDimensionKeeper* mDimensionKeeper = nullptr;
    al::CameraTicket* mObjectCamera = nullptr;
    al::MtxConnector* mMtxConnector = nullptr;
    al::KeyMoveCameraObj* mKeyMoveCameraObj = nullptr;
    al::CollisionObj* mCollisionObj = nullptr;
    sead::Vector3f mShadowMask;
    bool mIsCameraInterpolate = false;
    bool mIsTutorial = false;
    bool mIsCannotIn = false;
    bool mIsUseStartCamera = false;
    bool mIs160 = false;
    bool mIs161 = false;
    bool mIs162 = false;
    bool mIs163 = false;
    bool mIs164 = false;
    bool mIs165 = false;
    bool mIsExitOnly = false;
};

static_assert(sizeof(DokanMaze) == 0x168);
