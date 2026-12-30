#include "MapObj/Dokan.h"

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

#include "MapObj/DokanPuppetController.h"
#include "System/GameDataUtil.h"
#include "Util/ActorDimensionUtil.h"
#include "Util/AreaUtil.h"
#include "Util/InputInterruptTutorialUtil.h"
#include "Util/PlayerUtil.h"
#include "Util/SensorMsgFunction.h"

namespace {
NERVE_IMPL(Dokan, Wait)
NERVE_IMPL(Dokan, ReadyBind)
NERVE_IMPL(Dokan, In)
NERVE_IMPL(Dokan, WaitCameraInterpolate)
NERVE_IMPL(Dokan, WaitCameraKeyMove)
NERVE_IMPL(Dokan, WaitAppear)
NERVE_IMPL(Dokan, Out)
NERVE_IMPL(Dokan, WaitDisappear)
NERVE_IMPL(Dokan, Appear)
NERVE_IMPL(Dokan, Disappear)

NERVES_MAKE_NOSTRUCT(Dokan, Appear)
NERVES_MAKE_STRUCT(Dokan, ReadyBind, Disappear, WaitDisappear, Out, In, Wait, WaitCameraKeyMove,
                   WaitCameraInterpolate, WaitAppear)
}  // namespace

DokanInfo::DokanInfo(al::LiveActor* dokan, const al::ActorInitInfo& info) : parent(dokan) {
    al::tryGetArg(&isExitOnly, info, "IsExitOnly");

    if (al::isEqualString("DokanCrack", al::getModelName(dokan)))
        type = DokanType::DokanCrack;
    else if (al::isEqualString("Dokan2D", al::getModelName(dokan)))
        type = DokanType::Dokan2D;
    else
        type = DokanType::Dokan;

    al::tryGetArg(&isMoon, info, "IsMoon");

    switch (type) {
    case DokanType::Dokan: {
        sead::Vector3f upDir = {0.0f, 0.0f, 0.0f};
        sead::Vector3f gravity = al::getGravity(dokan);
        al::calcUpDir(&upDir, dokan);
        f32 dot = gravity.dot(upDir);

        if (al::isNear(dot, -1.0f))
            orientation = DokanOrientation::Up;
        else if (al::isNear(dot, 0.0f))
            orientation = DokanOrientation::Side;
        else if (al::isNear(dot, 1.0f))
            orientation = DokanOrientation::UpsideDown;
        break;
    }
    case DokanType::Dokan2D:
        if (!rs::isIn2DArea(parent, nullptr, nullptr))
            break;

        if (type == DokanType::Dokan2D && rs::isIn2DArea(parent, nullptr, nullptr)) {
            sead::Vector3f upDir = {0.0f, 0.0f, 0.0f};
            sead::Vector3f gravity = {0.0f, 0.0f, 0.0f};
            al::AreaObj* areaObj = rs::tryFind2DAreaObj(parent, nullptr, nullptr);
            if (!rs::calc2DAreaGravity(&gravity, areaObj, al::getTrans(parent)))
                gravity = al::getGravity(parent);
            al::calcUpDir(&upDir, parent);
            f32 dot = upDir.dot(gravity);

            if (al::isNear(dot, -1.0f, 0.1f))
                orientation = DokanOrientation::Up;
            else if (al::isNear(dot, 0.0f, 0.1f))
                orientation = DokanOrientation::Side;
            else if (al::isNear(dot, 1.0f, 0.1f))
                orientation = DokanOrientation::UpsideDown;
        }
        break;
    }

    if (rs::isInvalidChangeStage(parent))
        isInvalid = true;
}

Dokan::Dokan(const char* name) : al::LiveActor(name) {}

void Dokan::init(const al::ActorInitInfo& info) {
    if (al::isObjectName(info, "Dokan") || al::isObjectName(info, "DokanKoopa")) {
        DokanType dstType = DokanType::Dokan;
        if (al::calcLinkChildNum(info, "DstDokan") >= 1)
            dstType =
                al::isEqualString(al::getLinksActorObjectName(info, "DstDokan", 0), "Dokan2D") ?
                    DokanType::Dokan2D :
                    DokanType::Dokan;

        if (mDestinationDokan) {
            if (mDestinationDokan->getInfo()->type != DokanType::Dokan2D && dstType == DokanType::Dokan)
                al::initMapPartsActor(this, info, nullptr);
            else
                al::initActorWithArchiveName(this, info, "DokanChange2D", nullptr);
        } else if (dstType == DokanType::Dokan) {
            al::initMapPartsActor(this, info, nullptr);
        } else {
            al::initActorWithArchiveName(this, info, "DokanChange2D", nullptr);
        }
    } else {
        al::initMapPartsActor(this, info, nullptr);
    }

    mInfo = new DokanInfo(this, info);
    al::tryGetArg(&mIsCameraInterpolate, info, "CameraInterpolate");

    if (al::calcLinkChildNum(info, "DstDokan") > 0) {
        Dokan* dstPipe = new Dokan(al::getLinksActorDisplayName(info, "DstDokan", 0));

        dstPipe->mDestinationDokan = this;
        al::initLinksActor(dstPipe, info, "DstDokan", 0);
        mDestinationDokan = dstPipe;
    }

    al::tryGetArg(&mIsCannotIn, info, "IsCannotIn");

    bool isUseObjectCamera = false;
    al::tryGetArg(&isUseObjectCamera, info, "IsUseObjectCamera");
    bool isUseStartCamera = false;
    al::tryGetArg(&isUseStartCamera, info, "IsUseStartCamera");

    if (isUseObjectCamera) {
        mEntraceCamera = al::initObjectCamera(this, info, nullptr, nullptr);
    } else if (isUseStartCamera) {
        mIsUseStartCamera = true;
        mEntraceCamera = al::initEntranceCamera(this, al::getPlacementInfo(info), nullptr);
    }

    al::initNerve(this, &NrvDokan.ReadyBind, 0);

    if (mInfo->type == DokanType::Dokan2D) {
        mDimensionKeeper = rs::createDimensionKeeper(this);
        rs::updateDimensionKeeper(mDimensionKeeper);

        if (!rs::isIn2DArea(this)) {
            makeActorDead();
            return;
        }

        bool isNoSnap = false;
        al::tryGetArg(&isNoSnap, info, "IsNoSnap");
        if (!isNoSnap)
            rs::snap2DParallelizeFront(this, this, 500.0f);
    }

    mMtxConnector = al::tryCreateMtxConnector(this, info);
    mKeyMoveCameraObj = al::tryCreateLinksKeyMoveCameraObjWithInterpole(info, "KeyMoveCameraObj");

    mPuppetController = new DokanPuppetController(this);

    if (mInfo->isExitOnly && !mInfo->isSpecial())
        if (mDestinationDokan)
            makeActorDead();
        else
            makeActorAlive();
    else
        al::trySyncStageSwitchAppear(this);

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

    bool isNoShadow = false;
    al::tryGetArg(&isNoShadow, info, "IsNoShadow");
    if (isNoShadow && al::isExistShadowMask(this, "遮蔽影"))
        al::invalidateShadowMask(this, "遮蔽影");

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

void Dokan::initAfterPlacement() {
    if (mInfo->type == DokanType::Dokan2D) {
        u32 uVar1 = false;
        al::AreaObj* areaObj = rs::tryFind2DAreaObj(this, nullptr, nullptr);
        if (areaObj) {
            sead::Vector3f up = -al::getGravity(this);
            sead::Vector3f gravity2d;

            if (!rs::calc2DAreaGravity(&gravity2d, areaObj, al::getTrans(this)))
                gravity2d = al::getGravity(this);

            if (al::isNearZero(up.dot(gravity2d), 0.1f))
                up = -gravity2d;

            if (mInfo->orientation == DokanOrientation::Side) {
                sead::Vector3f sideDir;
                al::calcSideDir(&sideDir, this);
                al::parallelizeVec(&sideDir, up, sideDir);
                if (al::tryNormalizeOrZero(&sideDir))
                    uVar1 = al::isNear(sideDir.dot(up), 1.0f, 0.1f);
            } else {
                sead::Vector3f upDir;
                al::calcUpDir(&upDir, this);
                al::parallelizeVec(&upDir, up, upDir);
                if (al::tryNormalizeOrDirZ(&upDir))
                    uVar1 = al::isNear(upDir.dot(up), -1.0f, 0.1f);
            }

            if (mInfo->isVertical() && rs::get2DAreaSurfaceDistance(areaObj) > 1.0f) {
                sead::Vector3f lockDir;
                rs::calc2DAreaLockDir(&lockDir, areaObj, al::getTrans(this));

                sead::Vector3f frontDir;
                al::calcFrontDir(&frontDir, this);
                uVar1 = !al::isNear(frontDir.dot(lockDir), 1.0f, 0.1f);
            }
        }

        al::startVisAnimAndSetFrameAndStop(this, "Type", uVar1);
    }
    if (mMtxConnector)
        al::attachMtxConnectorToCollision(mMtxConnector, this, false);
}

void Dokan::appear() {
    al::LiveActor::appear();

    if (mCollisionObj)
        mCollisionObj->appear();
}

void Dokan::kill() {
    al::LiveActor::kill();

    if (mCollisionObj)
        mCollisionObj->kill();
}

void Dokan::control() {
    mPuppetController->update();
    if (mMtxConnector)
        al::connectPoseQT(this, mMtxConnector);

    mIs162 = mIs163;
    mIs163 = false;
}

void Dokan::endClipped() {
    al::LiveActor::endClipped();

    if (al::isExistShadowMask(this, "Body")) {
        al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
        al::hideShadowMask(this, "Body");
    }
}

void Dokan::attackSensor(al::HitSensor* self, al::HitSensor* other) {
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

bool Dokan::receiveMsg(const al::SensorMsg* message, al::HitSensor* other, al::HitSensor* self) {
    if ((al::isMsgPlayerDisregard(message) && mInfo->type == DokanType::Dokan2D) ||
        rs::isMsgPlayerDisregardHomingAttack(message))
        return true;

    if (al::isMsgPlayerDisregard(message))
        return !al::isSensorName(self, "LookTarget");

    if (rs::isMsgPlayerLookAtPosition(message)) {
        if (al::isSensorName(self, "LookTarget")) {
            rs::setMsgPlayerLookAtPosition(message, al::getSensorPos(this, "LookTarget"));
            return true;
        }
        return false;
    }

    if (al::isSensorName(self, "LookTarget"))
        return false;

    if (al::isMsgAskSafetyPoint(message))
        return true;

    if (mIsCannotIn || al::isNerve(this, &NrvDokan.Disappear) || mInfo->isExitOnly)
        return false;

    if (al::isMsgPlayerFloorTouch(message) && mInfo->orientation == DokanOrientation::Up) {
        mIsTutorial = true;
        if (mInfo->isSpecial() && !rs::isPlayer2D(this))
            return false;

        if (mInfo->orientation != DokanOrientation::Up || mPuppetController->getPlayerPuppet())
            return false;

        if (!al::isNerve(this, &NrvDokan.ReadyBind) &&
            !al::isNerve(this, &NrvDokan.WaitDisappear) && !al::isNerve(this, &NrvDokan.Out)) {
            al::setNerve(this, &NrvDokan.ReadyBind);
            return true;
        }

        return false;
    }

    if (al::isMsgPlayerHipDropAll(message) || rs::isMsgPlayerRollingObjHit(message)) {
        mIs161 = true;
        return false;
    }

    if (al::isMsgBindStart(message)) {
        if (mInfo->orientation == DokanOrientation::Up && !al::isNerve(this, &NrvDokan.ReadyBind))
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
        al::setNerve(this, &NrvDokan.In);
        return true;
    }

    if (al::isMsgBindCancel(message)) {
        mPuppetController->cancelBind();
        al::setNerve(this, &NrvDokan.Wait);
        return true;
    }

    return false;
}

void Dokan::startAppear() {
    al::invalidateClipping(this);
    al::startAction(this, "Appear");
    al::LiveActor::appear();

    if (al::isExistShadowMask(this, "Body")) {
        al::setShadowMaskSize(this, "Body", sead::Vector3f::zero);
        al::hideShadowMask(this, "Body");
    }

    if (al::isExistShadowMask(this, "遮蔽影"))
        al::hideShadowMask(this, "遮蔽影");

    al::setNerve(this, &Appear);
}

void Dokan::startDisappear() {
    al::setNerve(this, &NrvDokan.Disappear);
}

void Dokan::tryStartObjectCamera() {
    if (mEntraceCamera)
        al::startCamera(this, mEntraceCamera, -1);
}

void Dokan::tryEndObjectCamera() {
    if (mEntraceCamera && !mIsUseStartCamera && al::isActiveCamera(mEntraceCamera))
        al::endCamera(this, mEntraceCamera, -1, false);
}

bool Dokan::tryStartKeyMoveCamera() {
    if (getKeyMoveCamera()) {
        getKeyMoveCamera()->appear();
        return true;
    }
    return false;
}

bool Dokan::isEndKeyMoveCamera() const {
    return al::isDead(getKeyMoveCamera());
}

void Dokan::exeWait() {
    mIs160 = mIs161;
    mIs161 = false;
}

void Dokan::exeReadyBind() {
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

    al::setNerve(this, &NrvDokan.Wait);
}

void Dokan::exeIn() {
    if (mIsUseStartCamera && al::isActiveCamera(mEntraceCamera))
        al::endCamera(this, mEntraceCamera, -1, false);

    if (!mPuppetController->get_a0())
        return;

    if (mDestinationDokan->mIsUseStartCamera)
        al::invalidateEndEntranceCamera(this);

    if (tryStartKeyMoveCamera()) {
        al::setNerve(this, &NrvDokan.WaitCameraKeyMove);
        return;
    }

    mPuppetController->warp();

    if (mIsCameraInterpolate)
        al::startCameraInterpole(this, 0, -1);
    else
        al::requestCancelCameraInterpole(this, 0);

    mDestinationDokan->tryStartObjectCamera();
    al::setNerve(this, &NrvDokan.WaitCameraInterpolate);
}

void Dokan::exeWaitCameraInterpolate() {
    if (al::isActiveCameraInterpole(this, 0))
        return;

    if (mDestinationDokan->getInfo()->isExitOnly && !mDestinationDokan->getInfo()->isSpecial()) {
        mDestinationDokan->startAppear();
        al::setNerve(this, &NrvDokan.WaitAppear);
    } else {
        al::setNerve(this, &NrvDokan.Out);
    }
}

void Dokan::exeWaitCameraKeyMove() {
    if (al::isStep(this, 30))
        mPuppetController->warp();

    if (isEndKeyMoveCamera()) {
        mPuppetController->warp();
        mDestinationDokan->tryStartObjectCamera();

        if (mDestinationDokan->getInfo()->isExitOnly && !mDestinationDokan->getInfo()->isSpecial()) {
            mDestinationDokan->startAppear();
            al::setNerve(this, &NrvDokan.WaitAppear);
        } else {
            al::setNerve(this, &NrvDokan.Out);
        }
    }
}

void Dokan::exeWaitAppear() {
    if (al::isGreaterEqualStep(this, 50))
        al::setNerve(this, &NrvDokan.Out);
}

void Dokan::exeOut() {
    if (al::isFirstStep(this)) {
        mPuppetController->out();
        al::tryOnStageSwitch(mDestinationDokan, "SwitchOutOn");
    }

    mIs160 = mIs161;
    mIs161 = false;

    if (!mPuppetController->get_a1())
        return;

    al::tryOffStageSwitch(mDestinationDokan, "SwitchOutOn");
    if (mDestinationDokan->getInfo()->isExitOnly && !mDestinationDokan->getInfo()->isSpecial()) {
        al::setNerve(this, &NrvDokan.WaitDisappear);
        return;
    }

    if (al::isGreaterEqualStep(this, mInfo->isMoon ? 120 : 85)) {
        al::validateClipping(this);
        mDestinationDokan->tryEndObjectCamera();
        al::validateEndEntranceCamera(this);
        al::setNerve(this, &NrvDokan.Wait);
    }
}

void Dokan::exeWaitDisappear() {
    if (!al::isGreaterEqualStep(this, 30))
        return;

    if (al::isStep(this, 30))
        al::setNerve(mDestinationDokan, &NrvDokan.Disappear);

    if (mDestinationDokan->isUseStartCamera() && al::isLessStep(this, mInfo->isMoon ? 120 : 85))
        return;

    al::validateEndEntranceCamera(this);
    al::validateClipping(this);
    al::setNerve(this, &NrvDokan.Wait);
}

void Dokan::exeAppear() {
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

    if (al::isActionEnd(this)) {
        al::validateClipping(this);
        al::setNerve(this, &NrvDokan.Wait);
    }
}

void Dokan::exeDisappear() {
    if (al::isFirstStep(this)) {
        al::startAction(this, "Disappear");
        if (al::isExistShadowMask(this, "Body")) {
            sead::Vector3f size;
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
            sead::Vector3f size = mShadowMask;
            size.x = mShadowMask.x * scale;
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
