#pragma once

#include <basis/seadTypes.h>

#include "Library/LiveActor/LiveActor.h"

namespace al {
struct ActorInitInfo;
}  // namespace al

class DokanMaze;
class Shine;

class DokanMazeDirector : public al::LiveActor {
public:
    DokanMazeDirector(const char*);

    void init(const al::ActorInitInfo& info) override;
    void initLevel(const al::ActorInitInfo&, DokanMaze*);
    DokanMaze* getStartDokan();
    void setRandom();
    void setMiss();

    void exeWait();
    void exeInLevel();

private:
    s32 mMazeSize = 0;
    DokanMaze** mMazeDokans = nullptr;
    DokanMaze* mMazeStart = nullptr;
    DokanMaze* mMazeEnd = nullptr;
    DokanMazeDirector* mNextDirector = nullptr;
    Shine* mShineActor = nullptr;
    bool mIsMiss = true;
    bool mIs139 = false;
};

static_assert(sizeof(DokanMazeDirector) == 0x140);
