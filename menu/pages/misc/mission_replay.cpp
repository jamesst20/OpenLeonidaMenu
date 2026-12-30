#include "misc/mission_replay.hpp"

using namespace ol;

namespace {

constexpr int32_t doneFlag = 7;

void switchScript(const MissionPart &part, bool on) {
    const ScriptId id = scriptOf(part);
    menu::natives::missionScriptSwitch.call(id.lo, id.hi, on);
}

} // namespace

const char *MissionReplay::reasonAgainst(const MissionPart &part) const {
    if (isPending()) {
        return "Put back the mission that is replayed now first";
    }
    if (!part.isDone()) {
        return "Only a mission that is done can be replayed";
    }
    if (part.script == 0 || part.isHeldBack() || !part.isOpen()) {
        return "The game holds this mission back";
    }
    if (part.isOffered) {
        return "The game already offers this one";
    }
    return isAnyMissionRunning() ? "Finish the current mission first" : nullptr;
}

void MissionReplay::start(const MissionPart &part) {
    const MissionPart now = readAgain(part);
    if (const char *const reason = reasonAgainst(now)) {
        showProblem(reason);
        return;
    }
    part_ = now;
    pending_[RecordField] = part_.record;
    pending_[UndoneField] = 0;
    hasRun_ = false;
    switchScript(part_, true);
    if (!readPart().isOffered) {
        forget();
        showProblem("The game did not accept it.");
        return;
    }
    menu::natives::missionFlagClear.call(part_.record, doneFlag);
    pending_[UndoneField] = readPart().isDone() ? 0 : 1;
    showHelp([conditions = MissionConditions::of(part_)](TextWriter &out) {
        if (conditions.fitsCharacter() && conditions.fitsHour()) {
            out.write("The game offers it again. Go to its start.");
        } else {
            out.write("The game offers it again. Go to its start, but it ");
            conditions.writeProblem(out);
            out.append(".");
        }
    });
}

void MissionReplay::putBack() {
    if (!isPending()) {
        showProblem("No mission is replayed.");
        return;
    }
    if (readPart().isRunning) {
        showProblem("Leave the mission first.");
        return;
    }
    if (!part_.isOpen()) {
        /* Another save was loaded, in which it was not reached yet. */
        forget();
        showProblem("The game changed this mission since. It stays as it is.");
        return;
    }
    if (isUndone() && !part_.isDone()) {
        menu::natives::missionFlagSet.call(part_.record, doneFlag);
    }
    if (part_.isOffered) {
        switchScript(part_, false);
    }
    forget();
    showHelp("The mission is as it was.");
}

/* One that was undone stays pending until it is done again, so that it can be put back. The game goes on offering it
 * then, until it is switched off. */
void MissionReplay::update() {
    constexpr uint32_t checkFrames = 30;
    if (!isPending() || frameNumber() % checkFrames != 0) {
        return;
    }
    const MissionPart &part = readPart();
    hasRun_ = hasRun_ || part.isRunning;
    if (part.isDone() && !part.isRunning && (isUndone() || !part.isOffered)) {
        if (part.isOffered) {
            switchScript(part, false);
        }
        if (hasRun_) {
            showHelp("The replay is over.");
        }
        forget();
    }
}

void MissionReplay::writeStatus(TextWriter &out) {
    if (!isPending()) {
        out.write("none");
        return;
    }
    const MissionPart &part = readPart();
    const MissionConditions conditions = MissionConditions::of(part);
    if (part.isRunning) {
        out.write("running");
    } else if (!conditions.fitsCharacter() || !conditions.fitsHour()) {
        conditions.writeProblem(out);
    } else {
        out.write(part.isWaiting ? "waits at its start" : "not now");
    }
}

/* The script is looked up once, also after the menu started again. */
const MissionPart &MissionReplay::readPart() {
    const bool isFound = part_.record == pending_[RecordField] && part_.script != 0;
    part_ = isFound ? readAgain(part_) : findPart(pending_[RecordField]);
    return part_;
}

void MissionReplay::forget() {
    pending_[RecordField] = 0;
    pending_[UndoneField] = 0;
    hasRun_ = false;
}
