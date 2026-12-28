#include "MapObj/DokanMazeDirector.h"

#include "Library/Item/ItemUtil.h"
#include "Library/LiveActor/ActorClippingFunction.h"
#include "Library/LiveActor/ActorInitInfo.h"
#include "Library/LiveActor/ActorInitUtil.h"
#include "Library/LiveActor/ActorPoseUtil.h"
#include "Library/Math/MathUtil.h"
#include "Library/Nerve/NerveSetupUtil.h"
#include "Library/Nerve/NerveUtil.h"
#include "Library/Placement/PlacementFunction.h"
#include "Library/Placement/PlacementInfo.h"

#include "Item/Shine.h"
#include "MapObj/DokanMaze.h"
#include "Util/ItemUtil.h"

namespace {
NERVE_IMPL(DokanMazeDirector, Wait);
NERVE_IMPL(DokanMazeDirector, InLevel);

NERVES_MAKE_NOSTRUCT(DokanMazeDirector, Wait, InLevel);
}  // namespace

DokanMazeDirector::DokanMazeDirector(const char* name) : al::LiveActor(name) {}

void DokanMazeDirector::init(const al::ActorInitInfo& info) {
    al::initActor(this, info);
    al::initNerve(this, &Wait, 0);

    mMazeStart = new DokanMaze("DokanMazeStart");
    al::initLinksActor(mMazeStart, info, "DokanMazeStart", 0);
    mMazeStart->setIsExitOnly();
    mMazeEnd = mMazeStart;

    al::PlacementInfo placementInfo;
    if (al::tryGetLinksInfo(&placementInfo, info, "NextLevel")) {
        al::ActorInitInfo initInfo;
        initInfo.initViewIdSelf(&placementInfo, info);
        mNextDirector = new DokanMazeDirector("DokanMazeDirector");
        mNextDirector->initLevel(initInfo, mMazeStart);
    }

    mMazeSize = al::calcLinkChildNum(info, "DokanMaze");
    mMazeDokans = new DokanMaze*[mMazeSize];

    u32 random = al::getRandom(mMazeSize);
    for (s32 i = 0; i < mMazeSize; i++) {
        mMazeDokans[i] = new DokanMaze("Dokan");
        al::initLinksActor(mMazeDokans[i], info, "DokanMaze", i);
        mMazeDokans[i]->appear();
        if (random == i) {
            mMazeDokans[i]->set165(true);
            mMazeDokans[random]->setDestinationDokan(mNextDirector->mMazeStart);
        } else {
            mMazeDokans[i]->set165(false);
            mMazeDokans[i]->setDestinationDokan(mMazeEnd);
        }
    }
    mShineActor = rs::tryInitLinkShine(info, "ShineActor", 0);

    makeActorAlive();
    al::invalidateClipping(this);
}

void DokanMazeDirector::initLevel(const al::ActorInitInfo& info, DokanMaze* dokan) {
    al::initActor(this, info);
    al::initNerve(this, &Wait, 0);

    mMazeStart = new DokanMaze("DokanMazeStart");
    al::initLinksActor(mMazeStart, info, "DokanMazeStart", 0);
    mMazeStart->setIsExitOnly();
    mMazeEnd = dokan;

    al::PlacementInfo placementInfo;
    if (al::tryGetLinksInfo(&placementInfo, info, "NextLevel")) {
        al::ActorInitInfo initInfo;
        initInfo.initViewIdSelf(&placementInfo, info);
        mNextDirector = new DokanMazeDirector("DokanMazeDirector");
        mNextDirector->initLevel(initInfo, mMazeEnd);
    }

    mMazeSize = al::calcLinkChildNum(info, "DokanMaze");
    mMazeDokans = new DokanMaze*[mMazeSize];

    u32 random = al::getRandom(mMazeSize);
    for (s32 i = 0; i < mMazeSize; i++) {
        mMazeDokans[i] = new DokanMaze("Dokan");
        al::initLinksActor(mMazeDokans[i], info, "DokanMaze", i);
        if (random == i) {
            mMazeDokans[i]->set165(true);
            mMazeDokans[random]->setDestinationDokan(mNextDirector->mMazeStart);
        } else {
            mMazeDokans[i]->set165(false);
            mMazeDokans[i]->setDestinationDokan(mMazeEnd);
        }
    }
    mShineActor = rs::tryInitLinkShine(info, "ShineActor", 0);

    makeActorAlive();
    al::invalidateClipping(this);
}

DokanMaze* DokanMazeDirector::getStartDokan() {
    return mMazeStart;
}

void DokanMazeDirector::setRandom() {
    if (mIs139)
        return;
    mIs139 = true;

    u32 random = al::getRandom(mMazeSize);
    for (s32 i = 0; i < mMazeSize; i++) {
        if (random == i) {
            mMazeDokans[i]->set165(true);
            mMazeDokans[random]->setDestinationDokan(mNextDirector->mMazeStart);
        } else {
            mMazeDokans[i]->set165(false);
            mMazeDokans[i]->setDestinationDokan(mMazeEnd);
        }
    }

    if (mNextDirector)
        mNextDirector->setRandom();
}

void DokanMazeDirector::setMiss() {
    mIsMiss = false;
    if (mNextDirector)
        mNextDirector->setMiss();
}

void DokanMazeDirector::exeWait() {
    if (!mMazeStart->isAppearStart())
        return;

    if (!mIs139)
        setRandom();

    if (mMazeStart == mMazeEnd)
        setMiss();

    for (s32 i = 0; i < mMazeSize; i++)
        mMazeDokans[i]->startAppear();

    if (mShineActor) {
        mShineActor->appearPopup();
        if (mIsMiss) {
            sead::Vector3f frontDir;
            al::calcFrontDir(&frontDir, mShineActor);
            al::appearItemTiming(this, "ボーナス1", al::getTrans(mShineActor), frontDir, nullptr);
            al::appearItemTiming(this, "ボーナス2", al::getTrans(mShineActor), frontDir, nullptr);
        }
    }
    al::setNerve(this, &InLevel);
}

void DokanMazeDirector::exeInLevel() {
    if (!mIs139)
        al::getRandom();

    bool is164 = false;
    for (s32 i = 0; i < mMazeSize; i++) {
        if (mMazeDokans[i]->get164()) {
            is164 = true;
            break;
        }
    }

    if (is164) {
        for (s32 i = 0; i < mMazeSize; i++)
            mMazeDokans[i]->startDisappear();
        al::setNerve(this, &Wait);
    }
}
