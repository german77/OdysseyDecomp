#include "MapObj/DokanMaze.h"

#include "Library/Camera/CameraUtil.h"
#include "Library/Collision/PartsConnectorUtil.h"
#include "Library/LiveActor/ActorActionFunction.h"
#include "Library/LiveActor/ActorAnimFunction.h"
#include "Library/LiveActor/ActorClippingFunction.h"
#include "Library/LiveActor/ActorFlagFunction.h"
#include "Library/LiveActor/ActorInitUtil.h"
#include "Library/LiveActor/ActorModelFunction.h"
#include "Library/LiveActor/ActorPoseUtil.h"
#include "Library/LiveActor/ActorSensorUtil.h"
#include "Library/Math/MathUtil.h"
#include "Library/Nerve/NerveSetupUtil.h"
#include "Library/Nerve/NerveUtil.h"
#include "Library/Obj/CollisionObj.h"
#include "Library/Obj/KeyMoveCameraObj.h"
#include "Library/Obj/PartsFunction.h"
#include "Library/Placement/PlacementFunction.h"
#include "Library/Shadow/ActorShadowUtil.h"
#include "Library/Stage/StageSwitchUtil.h"

#include "MapObj/Dokan.h"
#include "MapObj/DokanPuppetController.h"
#include "System/GameDataUtil.h"
#include "Util/ActorDimensionUtil.h"
#include "Util/AreaUtil.h"
#include "Util/InputInterruptTutorialUtil.h"
#include "Util/PlayerUtil.h"
#include "Util/SensorMsgFunction.h"

namespace {
NERVE_IMPL(DokanMaze, Wait)
NERVE_IMPL(DokanMaze, ReadyBind)
NERVE_IMPL(DokanMaze, In)
NERVE_IMPL(DokanMaze, WaitCameraInterpolate)
NERVE_IMPL(DokanMaze, WaitCameraKeyMove)
NERVE_IMPL(DokanMaze, WaitAppear)
NERVE_IMPL(DokanMaze, Out)
NERVE_IMPL(DokanMaze, WaitDisappear)
NERVE_IMPL(DokanMaze, Appear)
NERVE_IMPL(DokanMaze, Disappear)

NERVES_MAKE_NOSTRUCT(DokanMaze, Appear, WaitAppear)
NERVES_MAKE_STRUCT(DokanMaze, ReadyBind, Disappear, WaitDisappear, Out, In, Wait, WaitCameraKeyMove,
                   WaitCameraInterpolate)
}  // namespace

DokanMaze::DokanMaze(const char* name) : al::LiveActor(name) {}

void DokanMaze::init(const al::ActorInitInfo& info) {
    al::initActorWithArchiveName(this, info, "Dokan", nullptr);
    mInfo = new DokanInfo(this, info);
    mIsUseStartCamera = true;
    mEntraceCamera = al::initEntranceCamera(this, al::getPlacementInfo(info), nullptr);
    al::initNerve(this, &NrvDokanMaze.ReadyBind, 0);
    mMtxConnector = al::tryCreateMtxConnector(this, info);
    mKeyMoveCameraObj = al::tryCreateLinksKeyMoveCameraObj(info, "KeyMoveCameraObj");
    mPuppetController = new DokanPuppetController(this);
    makeActorDead();

    if (al::isExistShadowMask(this, "Body")) {
        al::calcShadowMaskSize(&mShadowMask, this, "Body");

        sead::Vector3f upDir;
        al::calcUpDir(&upDir, this);
        al::setShadowMaskDropDir(this, -upDir);
    }

    if (al::isExistShadowMask(this, "Body")) {
        al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
        al::hideShadowMask(this, "Body");
    }

    if (mInfo->type == DokanType::Dokan) {
        const char* modelName = al::getModelName(this);

        if (al::isEqualString(modelName, "DokanMoon"))
            mCollisionObj = al::createCollisionObj(
                this, info, modelName, al::getHitSensor(this, "Body"), modelName, nullptr);
        else
            mCollisionObj = al::createCollisionObj(
                this, info, modelName, al::getHitSensor(this, "Body"), "Dokan", nullptr);

        if (al::isDead(this))
            mCollisionObj->makeActorDead();
        else
            mCollisionObj->makeActorAlive();
    }

    mIs160 = false;
    mIs161 = false;
    mIs162 = false;
    mIs163 = false;
}

void DokanMaze::initAfterPlacement() {
    if (mMtxConnector)
        al::attachMtxConnectorToCollision(mMtxConnector, this, false);
}

void DokanMaze::appear() {
    al::LiveActor::appear();

    if (mCollisionObj)
        mCollisionObj->appear();
}

void DokanMaze::kill() {
    al::LiveActor::kill();

    if (mCollisionObj)
        mCollisionObj->kill();
}

void DokanMaze::control() {
    mPuppetController->update();
    if (mMtxConnector)
        al::connectPoseQT(this, mMtxConnector);

    mIs162 = mIs163;
    mIs163 = false;
}

void DokanMaze::endClipped() {
    al::LiveActor::endClipped();

    if (al::isExistShadowMask(this, "Body")) {
        al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
        al::hideShadowMask(this, "Body");
    }
}

void DokanMaze::attackSensor(al::HitSensor* self, al::HitSensor* other) {
    if (mInfo->isInvalid)
        return;

    if (mInfo->type == DokanType::Dokan && mInfo->orientation == DokanOrientation::Side &&
        rs::isPlayerHack(this)) {
        sead::Vector3f frontDir = {0.0f, 0.0f, 0.0f};
        sead::Vector3f velocity = {0.0f, 0.0f, 0.0f};
        sead::Vector3f upDir = {0.0f, 0.0f, 0.0f};

        al::calcFrontDir(&frontDir, al::getSensorHost(other));
        velocity.set(al::getActorVelocity(other));
        al::calcUpDir(&upDir, this);

        sead::Vector3f dir;
        al::calcDirBetweenSensors(&dir, self, other);
        al::parallelizeVec(&velocity, upDir, velocity);

        if (frontDir.dot(upDir) < 0.0f && upDir.dot(velocity) < 0.0f && upDir.dot(dir) > 0.5f &&
            velocity.length() > 0.3f && rs::sendMsgCancelHackByDokan(other, self)) {
            rs::requestBindPlayer(this, al::getHitSensor(this, "Bind"));
            mIs163 = true;
            return;
        }
    }

    if (mInfo->type == DokanType::Dokan && mInfo->orientation == DokanOrientation::Up &&
        rs::isPlayerHack(this) && rs::isPlayerInputHoldSquat(this) &&
        rs::sendMsgCancelHackByDokan(other, self)) {
        rs::requestBindPlayer(this, al::getHitSensor(this, "Bind"));
        mIs163 = true;
    }
}

bool DokanMaze::receiveMsg(const al::SensorMsg* message, al::HitSensor* other,
                           al::HitSensor* self) {
    if (rs::isMsgPlayerDisregardHomingAttack(message))
        return true;

    if (al::isMsgPlayerDisregard(message))
        return !al::isSensorName(self, "LookTarget") || !mIs165;

    if (rs::isMsgPlayerLookAtPosition(message)) {
        if (al::isSensorName(self, "LookTarget") && mIs165) {
            rs::setMsgPlayerLookAtPosition(message, al::getSensorPos(this, "LookTarget"));
            return true;
        }
        return false;
    }

    if (al::isSensorName(self, "LookTarget"))
        return false;

    if (al::isMsgAskSafetyPoint(message))
        return true;

    if (mIsCannotIn || al::isNerve(this, &NrvDokanMaze.Disappear) || mInfo->isExitOnly ||
        mIsExitOnly)
        return false;

    if (al::isMsgPlayerFloorTouch(message) && mInfo->orientation == DokanOrientation::Up) {
        mIsTutorial = true;
        if (mInfo->type == DokanType::DokanCrack)
            return false;

        if (mInfo->orientation != DokanOrientation::Up || mPuppetController->getPlayerPuppet())
            return false;

        if (!al::isNerve(this, &NrvDokanMaze.ReadyBind) &&
            !al::isNerve(this, &NrvDokanMaze.WaitDisappear) &&
            !al::isNerve(this, &NrvDokanMaze.Out)) {
            al::setNerve(this, &NrvDokanMaze.ReadyBind);
            return true;
        }

        return false;
    }

    if (al::isMsgPlayerHipDropAll(message) || rs::isMsgPlayerRollingObjHit(message)) {
        mIs161 = true;
        return false;
    }

    if (al::isMsgBindStart(message)) {
        if (mInfo->orientation == DokanOrientation::Up && !al::isNerve(this, &NrvDokanMaze.ReadyBind))
            return false;

        if (mIs162 || mIs163)
            return true;

        return mPuppetController->judgeMsgBindStart(other, self, this, mInfo);
    }

    if (al::isMsgBindInit(message)) {
        if (mInfo->type == DokanType::Dokan)
            rs::tryCloseObjectTutorial(this, "Dokan");
        mPuppetController->startBind(other, self, this, mDestinationDokan, mInfo,
                                     mDestinationDokan->getInfo(), mIs160 || mIs161,
                                     mIs162 || mIs163);
        al::invalidateClipping(this);
        al::setNerve(this, &NrvDokanMaze.In);
        return true;
    }

    if (al::isMsgBindCancel(message)) {
        mPuppetController->cancelBind();
        al::setNerve(this, &NrvDokanMaze.Wait);
        return true;
    }

    return false;
}

void DokanMaze::startAppear() {
    al::invalidateClipping(this);
    al::startAction(this, "Appear");
    al::LiveActor::appear();

    if (al::isExistShadowMask(this, "Body")) {
        al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
        al::hideShadowMask(this, "Body");
    }

    if (al::isExistShadowMask(this, "遮蔽影"))
        al::hideShadowMask(this, "遮蔽影");

    mIs164 = false;
    al::setNerve(this, &Appear);
}

void DokanMaze::startDisappear() {
    al::setNerve(this, &NrvDokanMaze.Disappear);
}

void DokanMaze::tryStartObjectCamera() {
    if (mEntraceCamera)
        al::startCamera(this, mEntraceCamera, -1);
}

void DokanMaze::tryEndObjectCamera() {
    if (mEntraceCamera && !mIsUseStartCamera && al::isActiveCamera(mEntraceCamera))
        al::endCamera(this, mEntraceCamera, -1, false);
}

bool DokanMaze::tryStartKeyMoveCamera() {
    if (getKeyMoveCamera()) {
        getKeyMoveCamera()->appear();
        return true;
    }
    return false;
}

bool DokanMaze::isEndKeyMoveCamera() const {
    return al::isDead(getKeyMoveCamera());
}

bool DokanMaze::isAppearStart() {
    return al::isNerve(this, &Appear);
}

void DokanMaze::setIsExitOnly() {
    mIsExitOnly = true;
}

void DokanMaze::exeWait() {
    mIs160 = mIs161;
    mIs161 = false;
}

void DokanMaze::exeReadyBind() {
    mIs160 = mIs161;
    mIs161 = false;

    if (mIsTutorial) {
        if (al::isStep(this, 50) && !rs::isPlayerHack(this) && mInfo->type == DokanType::Dokan)
            rs::tryAppearObjectTutorial(this, "Dokan");
        mIsTutorial = false;
        return;
    }

    if (mInfo->type == DokanType::Dokan)
        rs::tryCloseObjectTutorial(this, "Dokan");

    al::setNerve(this, &NrvDokanMaze.Wait);
}

void DokanMaze::exeIn() {
    if (mIsUseStartCamera && al::isActiveCamera(mEntraceCamera))
        al::endCamera(this, mEntraceCamera, -1, false);

    if (!mPuppetController->get_a0())
        return;

    if (mDestinationDokan->isUseStartCamera())
        al::invalidateEndEntranceCamera(this);

    if (tryStartKeyMoveCamera()) {
        al::setNerve(this, &NrvDokanMaze.WaitCameraKeyMove);
        return;
    }

    mPuppetController->warp();

    if (mIsCameraInterpolate)
        al::startCameraInterpole(this, 0, -1);
    else
        al::requestCancelCameraInterpole(this, 0);

    mDestinationDokan->tryStartObjectCamera();
    al::setNerve(this, &NrvDokanMaze.WaitCameraInterpolate);
}

void DokanMaze::exeWaitCameraInterpolate() {
    if (al::isActiveCameraInterpole(this, 0))
        return;

    mDestinationDokan->startAppear();
    al::setNerve(this, &WaitAppear);
}

void DokanMaze::exeWaitCameraKeyMove() {
    if (al::isStep(this, 30))
        mPuppetController->warp();

    if (isEndKeyMoveCamera()) {
        mPuppetController->warp();
        mDestinationDokan->tryStartObjectCamera();
        mDestinationDokan->startAppear();
        al::setNerve(this, &WaitAppear);
    }
}

void DokanMaze::exeWaitAppear() {
    if (al::isGreaterEqualStep(this, 50))
        al::setNerve(this, &NrvDokanMaze.Out);
}

void DokanMaze::exeOut() {
    if (al::isFirstStep(this)) {
        mPuppetController->out();
        al::tryOnStageSwitch(mDestinationDokan, "SwitchOutOn");
    }

    mIs160 = mIs161;
    mIs161 = false;

    if (mPuppetController->get_a1()) {
        al::tryOffStageSwitch(mDestinationDokan, "SwitchOutOn");
        al::setNerve(this, &NrvDokanMaze.WaitDisappear);
    }
}

void DokanMaze::exeWaitDisappear() {
    if (!al::isGreaterEqualStep(this, 30))
        return;

    if (al::isStep(this, 30))
        al::setNerve(mDestinationDokan, &NrvDokanMaze.Disappear);

    if (mDestinationDokan->isUseStartCamera() && al::isLessStep(this, mInfo->isMoon ? 120 : 85))
        return;

    al::validateEndEntranceCamera(this);
    mIs164 = true;
    al::setNerve(this, &NrvDokanMaze.Wait);
}

void DokanMaze::exeAppear() {
    if (al::isFirstStep(this)) {
        al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
        if (mCollisionObj)
            mCollisionObj->appear();
    }

    if (al::isGreaterEqualStep(this, 15) && al::isLessEqualStep(this, 28)) {
        if (al::isExistShadowMask(this, "Body") && mInfo->orientation == DokanOrientation::Up)
            al::showShadowMask(this, "Body");

        f32 scale = (al::getNerveStep(this) - 15) / 13.0f;
        if (al::isExistShadowMask(this, "Body")) {
            sead::Vector3f size = mShadowMask;
            size.x = mShadowMask.x * scale;
            size.z = mShadowMask.z * scale;
            al::setShadowMaskSize(this, "Body", size);
        }
    }

    if (al::isActionEnd(this))
        al::setNerve(this, &NrvDokanMaze.Wait);
}

void DokanMaze::exeDisappear() {
    if (al::isFirstStep(this)) {
        al::startAction(this, "Disappear");
        if (al::isExistShadowMask(this, "Body")) {
            sead::Vector3f size = mShadowMask;
            size.x = mShadowMask.x;
            size.y = mShadowMask.y;
            size.z = mShadowMask.z;
            al::setShadowMaskSize(this, "Body", size);
        }
        if (al::isExistShadowMask(this, "Body") && mInfo->orientation == DokanOrientation::Up)
            al::showShadowMask(this, "Body");
    }
    if (al::isGreaterEqualStep(this, 27)) {
        f32 scale = (al::getNerveStep(this) - 27) / -13.0f + 1.0f;
        if (al::isExistShadowMask(this, "Body")) {
            sead::Vector3f size;
            size.x = mShadowMask.x * scale;
            size.y = mShadowMask.y;
            size.z = mShadowMask.z * scale;
            al::setShadowMaskSize(this, "Body", size);
        }
    }
    if (mInfo->orientation == DokanOrientation::Side && al::isStep(this, 18) && mCollisionObj)
        mCollisionObj->kill();

    if (al::isActionEnd(this))
        tryEndObjectCamera();

    if (al::isGreaterEqualStep(this, 40)) {
        if (mCollisionObj)
            mCollisionObj->kill();
        if (al::isExistShadowMask(this, "Body")) {
            al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
            al::hideShadowMask(this, "Body");
        }
        kill();
    }
}
