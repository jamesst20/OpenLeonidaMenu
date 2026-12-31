#include "ol/script_object.hpp"

#include "core/script_slot.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

/* --- Where the objects are ------------------------------------------------------------------- */

struct Service {
    uint32_t unknown1;
    uint32_t name;
    uint32_t unknown2;
    uint32_t script;
    uint32_t object; /* the table that it is in, and its place there */
    uint32_t unknown3;
};

static_assert(sizeof(Service) == 0x18, "the services must match the game");

constexpr uintptr_t objectTables = 0x15a8;
constexpr uintptr_t objectTableSize = 0x40;
constexpr uintptr_t objectTableStride = 0xc;

/* The game keeps marks in the highest bits of its pointers. */
constexpr uint64_t pointerBits = 0xffffffffffffff;

uintptr_t objectOf(uint32_t number) {
    constexpr uint32_t tableBits = 0xf;
    constexpr uint32_t placeBits = 0xffff;
    const uintptr_t all = memory::readPointer(addresses::scriptObjects.get());
    const uintptr_t table = all + objectTables + ((number & tableBits) * objectTableSize);
    const uintptr_t first = all != 0 ? memory::readPointer(table) : 0;
    if (first == 0 || memory::read<uint32_t>(table + objectTableStride) != sizeof(uintptr_t)) {
        return 0;
    }
    const uint64_t place = (number >> 4U) & placeBits;
    return memory::read<uint64_t>(first + (place * sizeof(uintptr_t))) & pointerBits;
}

/* --- What they are --------------------------------------------------------------------------- */

constexpr uintptr_t classId = 0x10;
constexpr uintptr_t classProgram = 0x50;
constexpr uintptr_t classMethods = 0x58;
constexpr uintptr_t classMethodCount = 0x7e;
constexpr uintptr_t programCode = 0xe8;
constexpr uintptr_t programOthers = 0x148; /* the programs that it uses, itself first */

bool isOf(uintptr_t object, const ScriptObject::Kind &kind) {
    const uintptr_t itsClass = object != 0 ? memory::readPointer(object) : 0;
    return itsClass != 0 && memory::read<uint64_t>(itsClass + classId) == kind.id &&
           memory::read<uint16_t>(itsClass + classMethodCount) == kind.methods;
}

/* A method as the game names it to run it. */
struct MethodCode {
    uint32_t place;
    uint32_t flags;
    uintptr_t program;
};

/* The program is 0 for a method that is not as expected. */
MethodCode codeOf(uintptr_t object, const ScriptObject::Method &method) {
    const uintptr_t itsClass = memory::readPointer(object);
    if (itsClass == 0 || !method.code.isKnown() || method.slot >= memory::read<uint16_t>(itsClass + classMethodCount)) {
        return {};
    }
    const uintptr_t program = memory::readPointer(itsClass + classProgram);
    const uintptr_t methods = memory::readPointer(itsClass + classMethods);
    const uintptr_t others = program != 0 ? memory::readPointer(program + programOthers) : 0;
    if (methods == 0 || others == 0 || memory::readPointer(others) != program) {
        return {};
    }
    /* The upper half would name another program, or a native. */
    const auto place = memory::read<uint64_t>(methods + (method.slot * sizeof(uint64_t)));
    const uintptr_t code = memory::readPointer(program + programCode);
    if (place != method.code.get() || code == 0 || memory::read<uint64_t>(code + place) != method.starts) {
        return {};
    }
    return {.place = static_cast<uint32_t>(place), .flags = 0, .program = program};
}

/* --- Running a method ------------------------------------------------------------------------ */

constexpr uintptr_t threadState = 0x34c;
constexpr uint8_t isAlive = 2;

constexpr uintptr_t contextState = 0x10;
constexpr uintptr_t contextUses = 0x11;
constexpr uintptr_t contextNumber = 0x14;
constexpr uint8_t isRunning = 1;
constexpr uint8_t isOver = 2;
constexpr uintptr_t endUse = 0xa0; /* in the vtable of a context */
constexpr uintptr_t goOn = 0xb8;

/* What the game keeps while one script runs inside another. */
struct Visit {
    uintptr_t scriptBefore = 0;
    uintptr_t script = 0;
    uintptr_t contextBefore = 0;
    uintptr_t context = 0;
    uint8_t stateBefore = 0;
    uint8_t unknown[0x3f] = {};
    bool isOn = true;
};

static_assert(offsetof(Visit, stateBefore) == 0x20, "a visit must match the game");
static_assert(offsetof(Visit, isOn) == 0x60, "a visit must match the game");

uintptr_t threadVariable(const ValueId &fromTheEnd) {
    const uintptr_t end = threadEnd();
    return end != 0 ? end - fromTheEnd.get() : 0;
}

/* The other script goes on in the context of the one that runs. The one that the menu makes for natives has no room
 * for that. */
bool isInsideAScript() {
    const uintptr_t running = threadVariable(values::scriptVariable);
    const uintptr_t context = running != 0 ? *reinterpret_cast<const uintptr_t *>(running) : 0;
    return context != 0 && *reinterpret_cast<const uintptr_t *>(context) == addresses::scriptPooledContextClass.get();
}

template <typename Function> Function *virtualFunction(uintptr_t object, uintptr_t place) {
    const uintptr_t functions = *reinterpret_cast<const uintptr_t *>(object);
    return *reinterpret_cast<Function *const *>(functions + place);
}

template <typename T> T &field(uintptr_t object, uintptr_t place) {
    return *reinterpret_cast<T *>(object + place);
}

/* The other script runs while this is there, as when the game goes from one to the other. */
class Visiting {
  public:
    /* `running` is the thread's variable with the context of the script that runs. */
    Visiting(uintptr_t script, volatile uintptr_t &running) : running_(running) {
        addresses::scriptEnter.function<void(uintptr_t, uintptr_t, Visit *, uint32_t, uint32_t)>()(script, 0, &visit_,
                                                                                                   1, 0);
    }

    ~Visiting() {
        const uintptr_t context = visit_.context;
        const uintptr_t before = visit_.contextBefore;
        if (field<uint8_t>(running_, contextUses) != 0) {
            const bool isLast = --field<uint8_t>(context, contextUses) == 0;
            virtualFunction<void(uintptr_t, uint32_t)>(context, endUse)(context, isLast ? 1 : 0);
            field<uint8_t>(context, contextState) = 0;
            if (isLast) {
                field<uint32_t>(context, contextNumber) = 0;
            }
        }
        if (before != 0) {
            field<uint8_t>(before, contextState) = visit_.stateBefore;
            virtualFunction<void(uintptr_t, Visit *)>(before, goOn)(before, &visit_);
        }
        const uintptr_t last = running_;
        if (last != before && field<uintptr_t>(last, 0) == addresses::scriptPooledContextClass.get()) {
            addresses::scriptContextPool.function<void(uintptr_t)>()(last);
        }
        running_ = before;
    }

    Visiting(const Visiting &) = delete;
    Visiting &operator=(const Visiting &) = delete;

    /* Returns false when it did not come to its end. */
    bool run(const MethodCode &method, List<const uint64_t> arguments, uint64_t *result) const {
        auto &state = field<uint8_t>(visit_.context, contextState);
        const uint8_t before = state;
        state = isRunning;
        addresses::scriptInvoke
            .function<void(uintptr_t, const MethodCode *, uint32_t, const uint64_t *, uint64_t *, uint32_t)>()(
                visit_.context, &method, static_cast<uint32_t>(arguments.size()), arguments.begin(), result,
                result != nullptr ? 1 : 0);
        const bool isDone = __atomic_load_n(&state, __ATOMIC_RELAXED) == isOver;
        state = before;
        return isDone;
    }

  private:
    volatile uintptr_t &running_;
    Visit visit_;
};

class Lock {
  public:
    Lock() { addresses::lockEnter.function<void(uintptr_t)>()(addresses::inventoryLock.get()); }
    ~Lock() { addresses::lockLeave.function<void(uintptr_t)>()(addresses::inventoryLock.get()); }
    Lock(const Lock &) = delete;
    Lock &operator=(const Lock &) = delete;
};

} // namespace

ScriptObject ScriptObject::service(uint32_t name, const Kind &kind) {
    constexpr uint32_t most = 1024;
    if (!areKnown(needs<scriptObjectNeeds>)) {
        return {};
    }
    const uintptr_t services = addresses::scriptServices.get();
    const auto count = memory::read<uint32_t>(services);
    const uintptr_t first = memory::readPointer(services + sizeof count);
    for (uint32_t i = 0; first != 0 && count <= most && i < count; i++) {
        const auto service = memory::read<Service>(first + (i * sizeof(Service)));
        if (service.name == name) {
            const uintptr_t object = objectOf(service.object);
            return isOf(object, kind) ? ScriptObject(object, service.script) : ScriptObject();
        }
    }
    return {};
}

ScriptObject ScriptObject::member(uint32_t place, const Kind &kind) const {
    const uintptr_t object = address_ != 0 ? memory::readPointer(address_ + place) : 0;
    return isOf(object, kind) ? ScriptObject(object, script_) : ScriptObject();
}

bool ScriptObject::has(const Method &method) const {
    return address_ != 0 && codeOf(address_, method).program != 0;
}

uintptr_t ScriptObject::codeAddress(const Method &method) const {
    const MethodCode code = address_ != 0 ? codeOf(address_, method) : MethodCode{};
    return code.program != 0 ? memory::readPointer(code.program + programCode) + code.place : 0;
}

bool ScriptObject::isReady() const {
    if (address_ == 0 || !isInsideAScript()) {
        return false;
    }
    const uintptr_t objects = threadVariable(values::scriptObjectsVariable);
    if (objects == 0 ||
        *reinterpret_cast<const uintptr_t *>(objects) != memory::read<uintptr_t>(addresses::scriptObjects.get())) {
        return false;
    }
    const uintptr_t script = addresses::scriptFind.function<uintptr_t(uint32_t)>()(script_);
    return script != 0 && memory::read<uintptr_t>(script) == addresses::scriptThreadClass.get() &&
           memory::read<uint8_t>(script + threadState) == isAlive;
}

bool ScriptObject::call(const Method &method, List<const uint64_t> arguments, uint64_t *result) const {
    const uintptr_t running = threadVariable(values::scriptVariable);
    if (running == 0 || !isReady() || arguments.size() > mostArguments) {
        return false;
    }
    const Lock lock;
    const MethodCode code = codeOf(address_, method);
    if (code.program == 0) {
        return false;
    }
    uint64_t all[mostArguments + 1] = {address_};
    for (int32_t i = 0; i < arguments.size(); i++) {
        all[i + 1] = arguments[i];
    }
    const Visiting visiting(addresses::scriptFind.function<uintptr_t(uint32_t)>()(script_),
                            *reinterpret_cast<volatile uintptr_t *>(running));
    return visiting.run(code, {all, arguments.size() + 1}, result);
}

} // namespace ol
