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

enum class DokanType {
    Dokan,
    Dokan2D,
    DokanCrack,
};

enum class DokanOrientation {
    Up,
    Side,
    UpsideDown,
};

struct DokanInfo {
    DokanInfo(al::LiveActor* parent_, const al::ActorInitInfo& info);

    bool isVertical() const {
        return orientation == DokanOrientation::Up || orientation == DokanOrientation::UpsideDown;
    }

    bool isSpecial() const { return type == DokanType::Dokan2D || type == DokanType::DokanCrack; }

    al::LiveActor* parent;
    DokanOrientation orientation = DokanOrientation::Up;
    DokanType type = DokanType::Dokan;
    DokanType type3 = DokanType::Dokan;
    bool isExitOnly = false;
    bool c = false;
    bool isMoon = false;
    bool isInvalid = false;
};

static_assert(sizeof(DokanInfo) == 0x18);

class Dokan : public al::LiveActor, public IUseDimension {
public:
    Dokan(const char* name);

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

    DokanInfo* getInfo() const { return mInfo; }

    bool isUseStartCamera() const { return mIsUseStartCamera; }

    al::KeyMoveCameraObj* getKeyMoveCamera() const {
        if (mKeyMoveCameraObj)
            return mKeyMoveCameraObj;
        if (mDestinationDokan)
            return mDestinationDokan->mKeyMoveCameraObj;
        return nullptr;
    }

private:
    Dokan* mDestinationDokan = nullptr;
    DokanInfo* mInfo = nullptr;
    DokanPuppetController* mPuppetController = nullptr;
    ActorDimensionKeeper* mDimensionKeeper = nullptr;
    al::CameraTicket* mEntraceCamera = nullptr;
    al::MtxConnector* mMtxConnector = nullptr;
    al::KeyMoveCameraObj* mKeyMoveCameraObj = nullptr;
    al::CollisionObj* mCollisionObj = nullptr;
    sead::Vector3f mShadowMask;
    bool mIsCameraInterpolate = false;
    bool mIsTutorial = false;
    bool mIsCannotIn = false;
    bool mIsUseStartCamera = false;
    bool mIs160;
    bool mIs161;
    bool mIs162;
    bool mIs163;
};

static_assert(sizeof(Dokan) == 0x168);
