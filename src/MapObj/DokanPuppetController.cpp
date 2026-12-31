#include "MapObj/DokanPuppetController.h"

#include "Library/Camera/CameraUtil.h"
#include "Library/Controller/PadRumbleFunction.h"
#include "Library/LiveActor/ActorActionFunction.h"
#include "Library/LiveActor/ActorPoseUtil.h"
#include "Library/LiveActor/ActorSceneFunction.h"
#include "Library/Math/MathUtil.h"
#include "Library/Math/MatrixUtil.h"
#include "Library/Nerve/NerveSetupUtil.h"
#include "Library/Nerve/NerveUtil.h"
#include "Library/Se/SeFunction.h"

#include "Library/LiveActor/ActorSensorUtil.h"
#include "MapObj/CapMessageShowInfo.h"
#include "MapObj/Dokan.h"
#include "Util/AreaUtil.h"
#include "Util/PlayerPuppetFunction.h"
#include "Util/PlayerPuppetFunction2D3D.h"
#include "Util/PlayerUtil.h"

namespace {
NERVE_IMPL(DokanPuppetController, Wait)
NERVE_IMPL(DokanPuppetController, MoveIn)
NERVE_IMPL(DokanPuppetController, In)
NERVE_IMPL(DokanPuppetController, DirectIn)
NERVE_IMPL(DokanPuppetController, Out)
NERVE_IMPL(DokanPuppetController, OnlyWarp)

NERVES_MAKE_NOSTRUCT(DokanPuppetController, Out)
NERVES_MAKE_STRUCT(DokanPuppetController, Wait, OnlyWarp, DirectIn, In, MoveIn, Out)
}  // namespace

const sead::Vector3f sJumpVel = {0.0f, 22.0f, 7.0f};
const sead::Vector3f sJumpVelMoon = {0.0f, 13.0f, 3.5f};

DokanPuppetController::DokanPuppetController(al::LiveActor* parent)
    : al::NerveStateBase("パペット操作者") {
    initNerve(&NrvDokanPuppetController.Wait);
}

static void calcOrientation(sead::Vector3f* side, sead::Vector3f* up, sead::Vector3f* trans,
                            const al::LiveActor* origin, DokanOrientation orientation) {
    if (orientation == DokanOrientation::Side) {
        al::calcUpDir(up, origin);
        al::calcSideDir(side, origin);
        sead::Vector3f gravity = {0.0f, 0.0f, 0.0f};
        if (!rs::calc2DAreaGravity(&gravity, rs::tryFind2DAreaObj(origin, nullptr, nullptr),
                                   al::getTrans(origin))) {
            gravity = al::getGravity(origin);
        }
        if (side->dot(gravity) > 0.0f)
            side->negate();
        al::calcTransLocalOffset(trans, origin, {0.0f, 250.0f, 0.0f});
        trans->x += gravity.x * 100.0f;
        trans->y += gravity.y * 100.0f;
        trans->z += gravity.z * 100.0f;
        return;
    }

    al::calcUpDir(side, origin);
    if (orientation == DokanOrientation::UpsideDown) {
        side->negate();
        al::calcSideDir(up, origin);
        up->negate();
        al::calcTransLocalOffset(trans, origin, {0.0f, 230.0f, 0.0f});
    } else {
        al::calcSideDir(up, origin);
        al::calcTransLocalOffset(trans, origin, {0.0f, 200.0f, 0.0f});
    }
}

static inline void calcMtx(sead::Matrix34f* mtx, IUsePlayerPuppet* puppet) {
    sead::Vector3f frontDir = {0.0f, 0.0f, 0.0f};
    sead::Vector3f upDir = {0.0f, 0.0f, 0.0f};
    rs::calcPuppetFront(&frontDir, puppet);
    rs::calcPuppetUp(&upDir, puppet);
    al::makeMtxFrontUpPos(mtx, frontDir, upDir, rs::getPuppetTrans(puppet));
}

static inline void calcAndUpdatePuppetQuat(IUsePlayerPuppet* puppet, sead::Quatf* quat,
                                           const sead::Vector3f& front, const sead::Vector3f& up) {
    al::makeQuatFrontUp(quat, front, up);
    rs::setPuppetQuat(puppet, *quat);
}

static inline void setPuppetOrientation(IUsePlayerPuppet* puppet, const sead::Vector3f& sider,
                                        const sead::Vector3f& upper, const sead::Vector3f& transer,
                                        const al::LiveActor* destinationDokan,
                                        DokanOrientation orientation) {
    sead::Quatf quat;
    sead::Vector3f side = sider;
    sead::Vector3f up = upper;
    sead::Vector3f trans = transer;
    calcOrientation(&side, &up, &trans, destinationDokan, orientation);
    rs::setPuppetTrans(puppet, trans);
    calcAndUpdatePuppetQuat(puppet, &quat, up, side);
}

bool DokanPuppetController::judgeMsgBindStart(al::HitSensor* other, al::HitSensor* self,
                                              const al::LiveActor* dokan, const DokanInfo* info) {
    if (mPlayerPuppet)
        return false;
    if (info->type3 == DokanType::Dokan2D)
        return true;
    if (!al::isSensorPlayer(other))
        return false;

    if (al::isNerve(this, &NrvDokanPuppetController.OnlyWarp))
        return false;

    al::LiveActor* sensorHost = al::getSensorHost(other);
    if ((info->type == DokanType::Dokan2D) != rs::isPlayer2D(sensorHost))
        return false;

    if (info->isInvalid) {
        rs::tryShowCapMsgWarpDisableInMiniGameDokan(dokan);
        return false;
    }

    switch (info->orientation) {
    case DokanOrientation::Up:
        return rs::isPlayerInputHoldSquat(dokan);
    case DokanOrientation::Side: {
        sead::Vector3f frontDir = {0.0f, 0.0f, 0.0f};
        sead::Vector3f upDir = {0.0f, 0.0f, 0.0f};
        rs::calcPlayerFrontDir(&frontDir, sensorHost);
        al::calcUpDir(&upDir, dokan);
        if (info->type == DokanType::Dokan2D &&
            !rs::isPlayerInputHoldEnterSideDokan2D(dokan, -upDir)) {
            return false;
        }

        sead::Vector3f velocity = rs::getPlayerVelocity(sensorHost);
        if (al::isNearZero(velocity))
            return false;
        al::parallelizeVec(&velocity, upDir, velocity);
        if (al::isNearZero(velocity, 0.4f))
            return false;
        sead::Vector3f gravity = {0.0f, 0.0f, 0.0f};
        if (info->type == DokanType::Dokan2D) {
            if (!rs::calc2DAreaGravity(&gravity, rs::tryFind2DAreaObj(dokan, nullptr, nullptr),
                                       al::getTrans(dokan))) {
                gravity.set(al::getGravity(dokan));
            }
        } else {
            gravity = -sead::Vector3f::ey;
        }

        sead::Vector3f distance;
        distance.setSub(al::getTrans(sensorHost), al::getTrans(dokan));
        al::tryNormalizeOrDirZ(&distance);
        return frontDir.dot(upDir) < 0.0f && gravity.dot(distance) >= 0.0f;
    }
    default:
        if (info->type == DokanType::Dokan2D) {
            if (!rs::isPlayerInputHoldEnterUpperDokan2D(dokan))
                return false;
        }

        sead::Vector3f gravity = {0.0f, 0.0f, 0.0f};
        if (info->type == DokanType::Dokan2D) {
            if (!rs::calc2DAreaGravity(&gravity, rs::tryFind2DAreaObj(dokan, nullptr, nullptr),
                                       al::getTrans(dokan))) {
                gravity.set(al::getGravity(dokan));
            }
        } else {
            gravity = -sead::Vector3f::ey;
        }

        if (!al::isNearZeroOrLess(rs::getPlayerVelocity(sensorHost).dot(-gravity))) {
            sead::Vector3f upDir;
            sead::Vector3f dir;
            al::calcUpDir(&upDir, dokan);
            al::calcDirBetweenSensors(&dir, self, other);
            if (al::calcAngleDegree(upDir, dir) < 20.0f)
                return true;
        }
        return false;
    }
}

void DokanPuppetController::startBind(al::HitSensor* other, al::HitSensor* self,
                                      const al::LiveActor* originDokan,
                                      const al::LiveActor* destinationDokan,
                                      const DokanInfo* originInfo, const DokanInfo* destinationInfo,
                                      bool a2, bool a3) {
    mIsDirect = a2;
    mOriginDokan = originDokan;
    mDestinationDokan = destinationDokan;
    mOriginInfo = originInfo;
    mDestinationInfo = destinationInfo;
    IUsePlayerPuppet* puppet = rs::startPuppet(self, other);
    _a0 = false;
    _a1 = false;
    mPlayerPuppet = puppet;
    _a3 = a3;

    rs::forcePutOnPuppetCapWithEffect(puppet);
    rs::clearStainEffect(mPlayerPuppet);
    rs::invalidateGuideArrow(mPlayerPuppet);

    if (!mOriginDokan) {
        rs::setPuppetVelocity(mPlayerPuppet, sead::Vector3f::zero);
        rs::hidePuppet(mPlayerPuppet);
        rs::invalidatePuppetSensor(mPlayerPuppet);
        rs::invalidatePuppetCollider(mPlayerPuppet);
        warp();
        if (destinationInfo->c)
            al::setNerve(this, &NrvDokanPuppetController.OnlyWarp);
        else
            al::setNerve(this, &NrvDokanPuppetController.Wait);
        return;
    }

    switch (mOriginInfo->orientation) {
    case DokanOrientation::Up:
        calcMoveMtxUp();
        break;
    case DokanOrientation::Side:
        calcMoveMtxSide();
        break;
    default:
        calcMoveMtxUpsideDown();
        break;
    }

    if (mIsDirect) {
        al::setNerve(this, &NrvDokanPuppetController.DirectIn);
        return;
    }

    rs::setPuppetVelocity(mPlayerPuppet, sead::Vector3f::zero);
    if (_a3) {
        sead::Quatf quat;
        sead::Vector3f trans;
        sead::Vector3f front;
        sead::Vector3f up;
        mtx.getTranslation(trans);
        mtx.getBase(front, 2);
        mtx.getBase(up, 1);
        rs::setPuppetTrans(mPlayerPuppet, trans);
        calcAndUpdatePuppetQuat(mPlayerPuppet, &quat, front, up);
        updatePuppetAction_();
        al::setNerve(this, &NrvDokanPuppetController.In);
        return;
    }

    al::setNerve(this, &NrvDokanPuppetController.MoveIn);
}

void DokanPuppetController::warp() {
    switch (mDestinationInfo->type) {
    case DokanType::Dokan2D:
        PuppetFunction2D3D::validate2DPuppet(mPlayerPuppet);
        break;
    case DokanType::DokanCrack:
        PuppetFunction2D3D::keepOn2DPuppet(mPlayerPuppet);
        break;
    default:
        PuppetFunction2D3D::endKeepOn2DPuppet(mPlayerPuppet);
        break;
    }

    IUsePlayerPuppet* puppet = mPlayerPuppet;
    sead::Vector3f trans = {0.0f, 0.0f, 0.0f};

    switch (mDestinationInfo->orientation) {
    case DokanOrientation::Up:
        if (mDestinationInfo->type == DokanType::Dokan2D)
            al::calcTransLocalOffset(&trans, mDestinationDokan, {0.0f, 200.0f, 0.0f});
        else
            al::calcTransLocalOffset(&trans, mDestinationDokan, {0.0f, 150.0f, 0.0f});
        break;
    case DokanOrientation::Side:
        if (mDestinationInfo->type == DokanType::Dokan2D) {
            sead::Vector3f up = {0.0f, 0.0f, 0.0f};
            sead::Vector3f side = {0.0f, 0.0f, 0.0f};
            calcOrientation(&side, &up, &trans, mDestinationDokan, DokanOrientation::Side);
        } else {
            al::calcTransLocalOffset(&trans, mDestinationDokan, {0.0f, 290.0f, 0.0f});
            trans += {0.0f, -100.0f, 0.0f};
        }

        break;
    default:
        al::calcTransLocalOffset(&trans, mDestinationDokan, {0.0f, 230.0f, 0.0f});
        break;
    }

    rs::resetPuppetPosition(puppet, trans);

    if (mDestinationInfo->type != DokanType::Dokan2D)
        PuppetFunction2D3D::invalidateSnap2DPuppet(mPlayerPuppet);
}

void DokanPuppetController::calcMoveMtxUp() {
    calcMtx(&mtx2, mPlayerPuppet);

    if (mOriginInfo->type == DokanType::Dokan2D) {
        sead::Vector3f up = {0.0f, 0.0f, 0.0f};
        sead::Vector3f side = {0.0f, 0.0f, 0.0f};
        sead::Vector3f trans = {0.0f, 0.0f, 0.0f};
        sead::Vector3f front = {0.0f, 0.0f, 0.0f};
        calcOrientation(&side, &up, &trans, mOriginDokan, mOriginInfo->orientation);
        rs::calcPuppetFront(&front, mPlayerPuppet);
        if (front.dot(up) < 0.0f)
            up.negate();
        al::makeMtxFrontUpPos(&mtx, side, up, trans);
    } else {
        sead::Vector3f trans;
        sead::Vector3f up = {0.0f, 0.0f, 0.0f};
        al::calcCameraDir(&up, mOriginDokan, 0);
        if (mIsHome)
            al::calcTransLocalOffset(&trans, mOriginDokan, {0.0f, 0.0f, 0.0f});
        else
            al::calcTransLocalOffset(&trans, mOriginDokan, {0.0f, 150.0f, 0.0f});
        al::makeMtxUpFrontPos(&mtx, sead::Vector3f::ey, up, trans);
    }
}

void DokanPuppetController::calcMoveMtxSide() {
    calcMtx(&mtx2, mPlayerPuppet);

    if (mOriginInfo->type == DokanType::Dokan2D) {
        sead::Vector3f up = {0.0f, 0.0f, 0.0f};
        sead::Vector3f side = {0.0f, 0.0f, 0.0f};
        sead::Vector3f trans = {0.0f, 0.0f, 0.0f};
        calcOrientation(&side, &up, &trans, mOriginDokan, mOriginInfo->orientation);
        up.negate();
        al::makeMtxUpFrontPos(&mtx, side, up, trans);
    } else {
        sead::Vector3f up = {0.0f, 0.0f, 0.0f};
        sead::Vector3f trans = {0.0f, 0.0f, 0.0f};
        al::calcUpDir(&up, mOriginDokan);
        up.negate();
        al::calcTransLocalOffset(&trans, mOriginDokan, {0.0f, 210.0f, 0.0f});
        trans += {0.0f, -100.0f, 0.0f};
        al::makeMtxUpFrontPos(&mtx, sead::Vector3f::ey, up, trans);
    }
}

void DokanPuppetController::calcMoveMtxUpsideDown() {
    calcMtx(&mtx2, mPlayerPuppet);

    if (mOriginInfo->type == DokanType::Dokan2D) {
        sead::Vector3f up = {0.0f, 0.0f, 0.0f};
        sead::Vector3f side = {0.0f, 0.0f, 0.0f};
        sead::Vector3f trans = {0.0f, 0.0f, 0.0f};
        sead::Vector3f front = {0.0f, 0.0f, 0.0f};
        calcOrientation(&side, &up, &trans, mOriginDokan, mOriginInfo->orientation);
        rs::calcPuppetFront(&front, mPlayerPuppet);
        if (front.dot(up) < 0.0f)
            up.negate();
        al::makeMtxFrontUpPos(&mtx, side, up, trans);
    } else {
        sead::Vector3f trans = {0.0f, 0.0f, 0.0f};
        sead::Vector3f cameraDir = {0.0f, 0.0f, 0.0f};
        al::calcCameraDir(&cameraDir, mOriginDokan, 0);
        al::calcTransLocalOffset(&trans, mOriginDokan, {0.0f, 230.0f, 0.0f});
        trans += {0.0f, 100.0f, 0.0f};
        al::makeMtxUpFrontPos(&mtx, sead::Vector3f::ey, cameraDir, trans);
    }
}

void DokanPuppetController::out() {
    al::setNerve(this, &Out);
}

void DokanPuppetController::cancelBind() {
    if (mPlayerPuppet) {
        rs::showPuppet(mPlayerPuppet);
        mPlayerPuppet = nullptr;
    }
    al::setNerve(this, &NrvDokanPuppetController.Wait);
}

void DokanPuppetController::exeWait() {}

void DokanPuppetController::exeMoveIn() {
    if (al::isFirstStep(this)) {
        rs::hidePuppetSilhouette(mPlayerPuppet);
        updatePuppetAction_();
        rs::invalidatePuppetCollider(mPlayerPuppet);
        rs::invalidatePuppetSensor(mPlayerPuppet);
    }

    if (!_a3) {
        sead::Quatf quat;
        sead::Matrix34f outMtx;
        f32 rate = al::calcNerveEaseOutRate(this, 12);
        al::blendMtx(&outMtx, mtx2, mtx, rate);

        sead::Vector3f trans;
        sead::Vector3f front;
        sead::Vector3f up;
        outMtx.getTranslation(trans);
        outMtx.getBase(front, 2);
        outMtx.getBase(up, 1);
        rs::setPuppetTrans(mPlayerPuppet, trans);
        calcAndUpdatePuppetQuat(mPlayerPuppet, &quat, front, up);
    }

    if (al::isStep(this, 6))
        rs::hidePuppetShadow(mPlayerPuppet);

    if (al::isGreaterEqualStep(this, 12)) {
        if (mOriginInfo->orientation == DokanOrientation::Up)
            updatePuppetAction_();
        al::setNerve(this, &NrvDokanPuppetController.In);
    }
}

void DokanPuppetController::exeIn() {
    if (al::isFirstStep(this)) {
        rs::hidePuppetSilhouette(mPlayerPuppet);
        rs::invalidatePuppetSensor(mPlayerPuppet);
        rs::invalidatePuppetCollider(mPlayerPuppet);
        al::startSe(mOriginDokan, "PgIn");
    }

    if (al::isStep(this, 5))
        alPadRumbleFunction::startPadRumbleNo3D(mOriginDokan, "ザザ（中）", -1);
    if (al::isStep(this, 20))
        alPadRumbleFunction::startPadRumbleNo3D(mOriginDokan, "ザザ（弱）", -1);
    if (al::isStep(this, 35))
        alPadRumbleFunction::startPadRumbleNo3D(mOriginDokan, "ザザ（微弱）", -1);

    s32 delay = 60;
    if (mDestinationDokan) {
        if (mOriginInfo->type == DokanType::Dokan2D) {
            if (mDestinationInfo->type == DokanType::Dokan)
                delay = 50;

        } else {
            if (mDestinationInfo->type == DokanType::Dokan2D)
                delay = 50;
        }
    }

    if (al::isGreaterEqualStep(this, delay)) {
        rs::hidePuppet(mPlayerPuppet);
        if (mDestinationDokan)
            al::requestCaptureScreenCover(mOriginDokan, 3);
        _a0 = true;
        al::setNerve(this, &NrvDokanPuppetController.Wait);
    }
}

void DokanPuppetController::exeDirectIn() {
    if (al::isFirstStep(this)) {
        rs::hidePuppetSilhouette(mPlayerPuppet);
        rs::hidePuppetShadow(mPlayerPuppet);
        rs::invalidatePuppetSensor(mPlayerPuppet);
        al::startSe(mOriginDokan, "PgDirectIn");
        if (mIsHome)
            alPadRumbleFunction::startPadRumbleNo3D(mOriginDokan, "ガタン（中）", -1);
        else
            al::startHitReaction(mOriginDokan, "ダイレクトイン");
        rs::invalidatePuppetCollider(mPlayerPuppet);
    }

    switch (mOriginInfo->orientation) {
    case DokanOrientation::Up: {
        sead::Vector3f trans = al::getTrans(mOriginDokan);
        f32 rate = al::calcNerveEaseOutRate(this, 3);
        sead::Vector3f puppetTrans;
        al::lerpVec(&puppetTrans, rs::getPuppetTrans(mPlayerPuppet), trans, rate);
        puppetTrans.y =
            sead::Mathf::max(trans.y - 30.0f, rs::getPuppetTrans(mPlayerPuppet).y - 45.0f);
        rs::setPuppetTrans(mPlayerPuppet, puppetTrans);
        break;
    }
    case DokanOrientation::Side: {
        sead::Vector3f upDir;
        sead::Vector3f trans = {0.0f, 0.0f, 0.0f};
        al::calcTransLocalOffset(&trans, mOriginDokan, {0.0f, 210.0f, 0.0f});
        trans.y -= 50.0f;

        al::calcUpDir(&upDir, mOriginDokan);
        trans -= upDir * 50.0f;
        f32 rate = al::calcNerveEaseOutRate(this, 8);
        sead::Vector3f puppetTrans;
        al::lerpVec(&puppetTrans, rs::getPuppetTrans(mPlayerPuppet), trans, rate);
        rs::setPuppetTrans(mPlayerPuppet, puppetTrans);
        break;
    }
    default:
        break;
    }

    if (al::isStep(this, 4)) {
        rs::hidePuppet(mPlayerPuppet);
        if (mIsHome)
            rs::startPuppetAction(mPlayerPuppet, "DokanInHome");
        else
            rs::startPuppetAction(mPlayerPuppet, "DokanIn");
    }

    s32 step = 30;
    if (mDestinationDokan) {
        if (mOriginInfo->type == DokanType::Dokan2D) {
            if (mDestinationInfo->type == DokanType::Dokan)
                step = 25;
        } else {
            if (mDestinationInfo->type == DokanType::Dokan2D)
                step = 25;
        }
    }

    if (al::isGreaterEqualStep(this, step)) {
        if (mDestinationDokan)
            al::requestCaptureScreenCover(mOriginDokan, 3);
        _a0 = true;
        al::setNerve(this, &NrvDokanPuppetController.Wait);
    }
}

void DokanPuppetController::exeOut() {
    if (al::isFirstStep(this)) {
        if (mDestinationInfo->isSpecial()) {
            setPuppetOrientation(mPlayerPuppet, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f},
                                 {0.0f, 0.0f, 0.0f}, mDestinationDokan,
                                 mDestinationInfo->orientation);
        }
        rs::showPuppet(mPlayerPuppet);
        rs::hidePuppetSilhouette(mPlayerPuppet);
        rs::hidePuppetShadow(mPlayerPuppet);

        if (mDestinationInfo->orientation == DokanOrientation::Side)
            rs::startPuppetAction(mPlayerPuppet, "DokanSideOut");
        else if (mDestinationInfo->orientation == DokanOrientation::UpsideDown)
            rs::startPuppetAction(mPlayerPuppet, "DokanOutUpsideDown");
        else
            rs::startPuppetAction(mPlayerPuppet, "DokanOut");
        al::startSe(mDestinationDokan, "PgOut");
    }
    if (al::isStep(this, 5))
        alPadRumbleFunction::startPadRumbleNo3D(mDestinationDokan, "ザザ（微弱）", -1);
    if (al::isStep(this, 20))
        alPadRumbleFunction::startPadRumbleNo3D(mDestinationDokan, "ザザ（弱）", -1);
    if (al::isStep(this, 35))
        alPadRumbleFunction::startPadRumbleNo3D(mDestinationDokan, "ザザ（中）", -1);

    if (al::isGreaterEqualStep(this, rs::getPuppetAnimFrameMax(mPlayerPuppet) - 1.0f) &&
        mDestinationInfo->type != DokanType::Dokan2D) {
        rs::validatePuppetCollider(mPlayerPuppet);
        rs::setPuppetVelocity(mPlayerPuppet, {0.0f, -2.0f, -0.0f});
    }

    if (!rs::isPuppetActionEnd(mPlayerPuppet))
        return;

    rs::showPuppetSilhouette(mPlayerPuppet);
    rs::showPuppetShadow(mPlayerPuppet);
    rs::validatePuppetSensor(mPlayerPuppet);
    if (mDestinationInfo->type == DokanType::Dokan2D) {
        rs::validatePuppetCollider(mPlayerPuppet);

        sead::Vector3f gravity = {0.0f, 0.0f, 0.0f};
        if (!rs::calc2DAreaGravity(&gravity,
                                   rs::tryFind2DAreaObj(mDestinationDokan, nullptr, nullptr),
                                   al::getTrans(mDestinationDokan))) {
            gravity = al::getGravity(mDestinationDokan);
        }
        gravity *= 2.0f;
        rs::setPuppetVelocity(mPlayerPuppet, gravity);
    } else {
        switch (mDestinationInfo->orientation) {
        case DokanOrientation::Up: {
            rs::startPuppetAction(mPlayerPuppet, "DokanJump");
            sead::Vector3f vel = mDestinationInfo->isMoon ? sJumpVelMoon : sJumpVel;
            vel.rotate(*mDestinationDokan->getBaseMtx());
            rs::setPuppetVelocity(mPlayerPuppet, vel);
            break;
        }
        case DokanOrientation::Side:
            rs::endBindOnGroundAndPuppetNull(&mPlayerPuppet);
            _a1 = true;
            al::setNerve(this, &NrvDokanPuppetController.Wait);
            return;
        default:
            rs::startPuppetAction(mPlayerPuppet, "DokanJump");
            rs::setPuppetVelocity(mPlayerPuppet, sead::Vector3f::zero);
            break;
        }
    }
    rs::endBindAndPuppetNull(&mPlayerPuppet);
    _a1 = true;
    al::setNerve(this, &NrvDokanPuppetController.Wait);
}

void DokanPuppetController::exeOnlyWarp() {
    if (al::isFirstStep(this)) {
        rs::showPuppet(mPlayerPuppet);
        if (mDestinationInfo->type == DokanType::Dokan2D) {
            rs::validatePuppetCollider(mPlayerPuppet);

            sead::Vector3f gravity = {0.0f, 0.0f, 0.0f};
            if (!rs::calc2DAreaGravity(&gravity,
                                       rs::tryFind2DAreaObj(mDestinationDokan, nullptr, nullptr),
                                       al::getTrans(mDestinationDokan))) {
                gravity = al::getGravity(mDestinationDokan);
            }
            gravity *= 2.0f;
            rs::setPuppetVelocity(mPlayerPuppet, gravity);
            rs::endBindAndPuppetNull(&mPlayerPuppet);
        } else {
            switch (mDestinationInfo->orientation) {
            case DokanOrientation::Up: {
                rs::startPuppetAction(mPlayerPuppet, "DokanJump");
                sead::Vector3f vel = mDestinationInfo->isMoon ? sJumpVelMoon : sJumpVel;
                vel.rotate(*mDestinationDokan->getBaseMtx());
                rs::setPuppetVelocity(mPlayerPuppet, vel);
                rs::endBindAndPuppetNull(&mPlayerPuppet);
                break;
            }
            default:
                rs::endBindOnGroundAndPuppetNull(&mPlayerPuppet);
                break;
            }
        }
        _a1 = true;
    }
    al::setNerve(this, &NrvDokanPuppetController.Wait);
}

inline void DokanPuppetController::updatePuppetAction_() {
    switch (mOriginInfo->orientation) {
    case DokanOrientation::Side:
        rs::startPuppetAction(mPlayerPuppet, "DokanSideIn");
        break;
    case DokanOrientation::UpsideDown:
        rs::startPuppetAction(mPlayerPuppet, "DokanInUpsideDown");
        break;
    default:
        if (mIsHome)
            rs::startPuppetAction(mPlayerPuppet, "DokanInHome");
        else
            rs::startPuppetAction(mPlayerPuppet, "DokanIn");
        break;
    }
}
